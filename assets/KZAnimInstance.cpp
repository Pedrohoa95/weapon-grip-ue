#include "AI/KZAnimInstance.h"
#include "AI/KZGripPose.h"
#include "Animation/AnimSingleNodeInstanceProxy.h"
#include "Animation/AnimSequence.h"
#include "BoneContainer.h"
#include "BonePose.h"
#include "TwoBoneIK.h"

namespace
{
	struct FKZAnimProxy : public FAnimSingleNodeInstanceProxy
	{
		explicit FKZAnimProxy(UAnimInstance* Instance) : FAnimSingleNodeInstanceProxy(Instance) {}

		TArray<FTransform> Last, From; // pose mostrada e pose de onde a troca saiu
		FKZArmIK Arm[2]; // 0 esquerdo, 1 direito
		float ToolRadius[2] = {}, Weight[2] = {};
		struct FHandPose { KZGrip::FHand Hand; bool bMeasured = false; float Radius = -1.f, Tilt = 0.f; FTransform Finger[KZGrip::NumFingers][3]; } Hands[2];
		float Fade = 0.f, Elapsed = 0.f, Delta = 0.f;

		virtual void PreUpdate(UAnimInstance* Instance, float DeltaSeconds) override
		{
			FAnimSingleNodeInstanceProxy::PreUpdate(Instance, DeltaSeconds);
			Delta = DeltaSeconds;
		}

		virtual bool Evaluate(FPoseContext& Output) override
		{
			const bool bResult = FAnimSingleNodeInstanceProxy::Evaluate(Output);
			Elapsed += Delta;
			const float Step = Delta;
			Delta = 0.f;
			const int32 Num = Output.Pose.GetNumBones();
			if (Elapsed < Fade && From.Num() == Num) // mudou o LOD: troca direto
			{
				const float Alpha = FMath::SmoothStep(0.f, 1.f, Elapsed / Fade);
				for (const FCompactPoseBoneIndex Bone : Output.Pose.ForEachBoneIndex())
				{
					const FTransform To = Output.Pose[Bone];
					Output.Pose[Bone].Blend(From[Bone.GetInt()], To, Alpha);
					Output.Pose[Bone].NormalizeRotation();
				}
			}
			Last.SetNum(Num);
			for (const FCompactPoseBoneIndex Bone : Output.Pose.ForEachBoneIndex()) Last[Bone.GetInt()] = Output.Pose[Bone];
			for (int32 Side = 0; Side < 2; ++Side)
			{
				const float Goal = Arm[Side].bOn ? 1.f : 0.f;
				Weight[Side] = Arm[Side].Speed > 0.f ? FMath::FInterpConstantTo(Weight[Side], Goal, Step, Arm[Side].Speed) : Goal;
				if (Weight[Side] > 0.f) SolveArm(Output, Arm[Side], Side, FMath::SmoothStep(0.f, 1.f, Weight[Side]));
				if (ToolRadius[Side] > 0.f && Weight[Side] < 1.f) CloseHand(Output, Side, ToolRadius[Side], KZGrip::HeldTilt);
			}
			return bResult;
		}

		FCompactPoseBoneIndex Compact(const FPoseContext& Output, int32 SkeletonBone) const
		{
			const FBoneContainer& BC = Output.Pose.GetBoneContainer();
			return SkeletonBone == INDEX_NONE ? FCompactPoseBoneIndex(INDEX_NONE) : BC.MakeCompactPoseIndex(FMeshPoseBoneIndex(SkeletonBone));
		}

		const KZGrip::FHand& Measured(const FPoseContext& Output, int32 Side)
		{
			FHandPose& P = Hands[Side];
			if (!P.bMeasured) { P.Hand = KZGrip::Measure(Output.Pose.GetBoneContainer().GetReferenceSkeleton(), Side == 1); P.bMeasured = true; }
			return P.Hand;
		}

		// Põe os dedos na pose de pegada; só recalcula quando o cabo ou a inclinação mudam. Radius no espaço da mão.
		void CloseHand(FPoseContext& Output, int32 Side, float Radius, float Tilt)
		{
			const KZGrip::FHand& H = Measured(Output, Side);
			if (!H.IsValid()) return;
			FHandPose& P = Hands[Side];
			if (!FMath::IsNearlyEqual(P.Radius, Radius, 0.01f) || FMath::Abs(P.Tilt - Tilt) > 0.5f)
			{
				KZGrip::Close(H, Radius, Tilt, P.Finger);
				P.Radius = Radius;
				P.Tilt = Tilt;
			}
			for (int32 f = 0; f < KZGrip::NumFingers; ++f)
				for (int32 j = 0; j < 3 && H.Finger[f][0] != INDEX_NONE; ++j)
				{
					const FCompactPoseBoneIndex B = Compact(Output, H.Finger[f][j]);
					if (B != INDEX_NONE) Output.Pose[B] = j ? P.Finger[f][j].GetRelativeTransform(P.Finger[f][j - 1]) : P.Finger[f][0];
				}
		}

		void HookHand(FPoseContext& Output, const KZGrip::FHand& H, const FTransform (&Finger)[KZGrip::NumFingers][3])
		{
			for (int32 f = 0; f < KZGrip::NumFingers; ++f)
				for (int32 j = 0; j < 3 && H.Finger[f][0] != INDEX_NONE; ++j)
					if (const FCompactPoseBoneIndex B = Compact(Output, H.Finger[f][j]); B != INDEX_NONE)
						Output.Pose[B] = j ? Finger[f][j].GetRelativeTransform(Finger[f][j - 1]) : Finger[f][0];
		}

		// Quanto o peito saiu da pose de referência, no espaço do componente.
		static FTransform ChestMove(const FPoseContext& Output, FCSPose<FCompactPose>& CS, FCompactPoseBoneIndex Chest)
		{
			FTransform Ref = FTransform::Identity;
			for (FCompactPoseBoneIndex B = Chest; B != INDEX_NONE; B = Output.Pose.GetParentBoneIndex(B)) Ref = Ref * Output.Pose.GetBoneContainer().GetRefPoseTransform(B);
			const FTransform Cur = CS.GetComponentSpaceTransform(Chest);
			const FQuat Q = Cur.GetRotation() * Ref.GetRotation().Inverse();
			return FTransform(Q, Cur.GetLocation() - Q.RotateVector(Ref.GetLocation()));
		}

		// IK de dois ossos no espaço do componente. O pulso sai do cabo: a palma encosta nele e a mão gira para seguir o antebraço.
		void SolveArm(FPoseContext& Output, FKZArmIK IK, int32 Side, float Alpha)
		{
			const KZGrip::FHand& Hand = Measured(Output, Side);
			if (!Hand.IsValid()) return;
			const FCompactPoseBoneIndex H = Compact(Output, Hand.Bone);
			if (H == INDEX_NONE) return;
			const FCompactPoseBoneIndex L = Output.Pose.GetParentBoneIndex(H), U = Output.Pose.GetParentBoneIndex(L);
			FCSPose<FCompactPose> CS;
			CS.InitPose(Output.Pose);
			const FCompactPoseBoneIndex Clavicle = Output.Pose.GetParentBoneIndex(U);
			const FTransform Parent = CS.GetComponentSpaceTransform(Clavicle);
			if (IK.bChest)
			{
				const FTransform Move = ChestMove(Output, CS, Output.Pose.GetParentBoneIndex(Clavicle));
				const FQuat Lean = FQuat::Slerp(FQuat::Identity, Move.GetRotation(), 0.25f); // correndo o tronco deita; a tocha e as hastes ficam quase em pé
				IK.Grip = FTransform(Lean * IK.Grip.GetRotation(), Move.TransformPosition(IK.Grip.GetLocation()));
				IK.Pole = Move.TransformPosition(IK.Pole);
				IK.Forward = Lean.RotateVector(IK.Forward);
			}
			FTransform Fingers[KZGrip::NumFingers][3], String;
			if (IK.bHook) KZGrip::Hook(Hand, Fingers, String);
			const FTransform Upper = CS.GetComponentSpaceTransform(U), Lower = CS.GetComponentSpaceTransform(L), Wrist = CS.GetComponentSpaceTransform(H);
			const float Scale = FMath::Max(0.001f, (float)Wrist.GetScale3D().X), Radius = IK.Radius / Scale;
			const FVector Z = IK.Grip.GetUnitAxis(EAxis::Z);
			FTransform TU = Upper, TL = Lower, TH = Wrist;
			float Tilt = KZGrip::HeldTilt;
			for (int32 Pass = 0; Pass < 4; ++Pass) // o pulso depende do antebraço e o antebraço do pulso
			{
				const FVector Fore = (IK.Grip.GetLocation() - TL.GetLocation()).GetSafeNormal();
				const FVector Along = IK.Forward.IsZero() ? Fore : IK.Forward;
				if (!IK.bHeld) Tilt = FMath::Clamp(FMath::RoundToFloat(FMath::RadiansToDegrees(FMath::Asin(FMath::Clamp((float)(Fore | Z), -1.f, 1.f)))), KZGrip::MinTilt, KZGrip::MaxTilt);
				const FTransform Handle = IK.bHook ? String : KZGrip::Handle(Hand, Radius, Tilt);
				const FQuat Rot = FRotationMatrix::MakeFromZX(Z, Along).ToQuat() * Handle.GetRotation().Inverse();
				TU = Upper; TL = Lower; TH = Wrist;
				AnimationCore::SolveTwoBoneIK(TU, TL, TH, IK.Pole, IK.Grip.GetLocation() - Rot.RotateVector(Handle.GetLocation() * Scale), true, 1.0, 1.3);
				TH.SetRotation(Rot);
			}
			// Parte do giro da mão vai para o antebraço, como no corpo de verdade: sem isso o pulso torce como um pano.
			const FVector Bone = (TH.GetLocation() - TL.GetLocation()).GetSafeNormal();
			const FQuat Rest = TL.GetRotation() * Output.Pose.GetBoneContainer().GetRefPoseTransform(H).GetRotation();
			FQuat Swing, Twist;
			(TH.GetRotation() * Rest.Inverse()).ToSwingTwist(Bone, Swing, Twist);
			Twist.EnforceShortestArcWith(FQuat::Identity);
			TL.SetRotation(FQuat::Slerp(FQuat::Identity, Twist, 0.7f) * TL.GetRotation());
			auto Mix = [&](FCompactPoseBoneIndex B, const FTransform& To) { const FTransform A = Output.Pose[B]; Output.Pose[B].Blend(A, To, Alpha); };
			Mix(U, TU.GetRelativeTransform(Parent));
			Mix(L, TL.GetRelativeTransform(TU));
			Mix(H, TH.GetRelativeTransform(TL));
			if (IK.bHook) HookHand(Output, Hand, Fingers);
			else CloseHand(Output, Side, Radius, Tilt);
		}
	};
}

FAnimInstanceProxy* UKZAnimInstance::CreateAnimInstanceProxy()
{
	return new FKZAnimProxy(this);
}

void UKZAnimInstance::Play(UAnimSequence* Seq, bool bLoop, float Fade)
{
	FKZAnimProxy& Proxy = GetProxyOnGameThread<FKZAnimProxy>();
	Proxy.From = Proxy.Last;
	Proxy.Fade = Fade;
	Proxy.Elapsed = 0.f;
	SetAnimationAsset(Seq, bLoop);
	SetPosition(0.f, false);
	SetPlaying(true);
}

void UKZAnimInstance::SetArmIK(bool bRight, const FKZArmIK& IK)
{
	GetProxyOnGameThread<FKZAnimProxy>().Arm[bRight ? 1 : 0] = IK;
}

void UKZAnimInstance::SetToolRadius(float Radius, bool bRight)
{
	GetProxyOnGameThread<FKZAnimProxy>().ToolRadius[bRight ? 1 : 0] = Radius;
}
