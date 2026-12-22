#include "AI/KZGripPose.h"
#include "ReferenceSkeleton.h"

namespace KZGrip
{
	static constexpr float FingerThickness = 0.078f; // meia espessura do dedo, em comprimentos de mão (medida na malha do Pedro)
	static constexpr int32 Thumb = 4;

	FHand Measure(const FReferenceSkeleton& Skeleton, bool bRight)
	{
		static const TCHAR* Names[NumFingers] = { TEXT("index"), TEXT("middle"), TEXT("ring"), TEXT("pinky"), TEXT("thumb") };
		FHand H;
		const TCHAR* Side = bRight ? TEXT("r") : TEXT("l");
		const TCHAR* MixamoSide = bRight ? TEXT("RightHand") : TEXT("LeftHand");
		H.Bone = Skeleton.FindBoneIndex(*FString::Printf(TEXT("hand_%s"), Side));
		const bool bMixamo = H.Bone == INDEX_NONE;
		if (bMixamo) H.Bone = Skeleton.FindBoneIndex(MixamoSide);
		if (H.Bone == INDEX_NONE) return H;
		const TArray<FTransform>& Local = Skeleton.GetRefBonePose();
		auto Find = [&](int32 Finger, int32 Joint)
		{
			if (bMixamo) return Skeleton.FindBoneIndex(*FString::Printf(TEXT("%s%s%d"), MixamoSide, Names[Finger], Joint)); // nomes de osso não diferenciam maiúsculas
			return Skeleton.FindBoneIndex(*FString::Printf(TEXT("%s_%02d%s_%s"), Names[Finger], Joint, Joint < 4 ? TEXT("") : TEXT("_leaf"), Side));
		};
		for (int32 f = 0; f < NumFingers; ++f)
		{
			int32 Parent = H.Bone;
			FTransform T = FTransform::Identity;
			for (int32 j = 0; j < 3; ++j)
			{
				const int32 B = Find(f, j + 1);
				if (B == INDEX_NONE || Skeleton.GetParentIndex(B) != Parent) { H.Finger[f][0] = INDEX_NONE; break; }
				T = Local[B] * T;
				H.Finger[f][j] = Parent = B;
				H.Ref[f][j] = T;
			}
			if (H.Finger[f][0] == INDEX_NONE) continue;
			const int32 Leaf = Find(f, 4);
			const FVector Last = H.Ref[f][2].GetLocation();
			H.Tip[f] = Leaf != INDEX_NONE ? (Local[Leaf] * T).GetLocation() : Last + (Last - H.Ref[f][1].GetLocation()) * 0.8f;
		}
		int32 Low = 3; // modelos simples não têm todos os dedos
		while (Low > 0 && H.Finger[Low][0] == INDEX_NONE) --Low;
		if (H.Finger[0][0] == INDEX_NONE || (Low == 0 && H.Finger[Thumb][0] == INDEX_NONE)) return H;
		const FVector Knuckle = H.Ref[H.Finger[1][0] != INDEX_NONE ? 1 : 0][0].GetLocation();
		// Mão de luva (só indicador e polegar): o lado do polegar sai do próprio polegar.
		H.K = Low == 0 ? FVector::VectorPlaneProject(H.Ref[Thumb][0].GetLocation(), Knuckle.GetSafeNormal()).GetSafeNormal()
			: (H.Ref[0][0].GetLocation() - H.Ref[Low][0].GetLocation()).GetSafeNormal();
		H.F = (Knuckle - H.K * (Knuckle | H.K)).GetSafeNormal();
		H.N = bRight ? H.F ^ H.K : H.K ^ H.F;
		H.Length = Knuckle.Size();
		return H;
	}

	FTransform Handle(const FHand& H, float Radius, float Tilt)
	{
		float S, C;
		FMath::SinCos(&S, &C, FMath::DegreesToRadians(Tilt));
		const FVector Z = H.K * C + H.F * S;
		return FTransform(FRotationMatrix::MakeFromZX(Z, H.F).ToQuat(), H.F * (0.86f * H.Length) + H.N * (0.15f * H.Length + Radius));
	}

	// Do segmento A-B ao eixo do cabo; o começo (a junta) não conta, já estava no lugar.
	static float ToAxis(const FVector& A, const FVector& B, const FTransform& Axis)
	{
		const FVector Z = Axis.GetUnitAxis(EAxis::Z);
		float Best = MAX_flt;
		for (int32 i = 1; i <= 8; ++i)
		{
			const FVector P = FMath::Lerp(A, B, i / 8.f) - Axis.GetLocation();
			Best = FMath::Min(Best, (float)(P - Z * (P | Z)).Size());
		}
		return Best;
	}

	static FTransform Turn(const FTransform& T, const FVector& Pivot, const FQuat& Q)
	{
		return FTransform(Q * T.GetRotation(), Pivot + Q.RotateVector(T.GetLocation() - Pivot), T.GetScale3D());
	}

	void Close(const FHand& H, float Radius, float Tilt, FTransform (&Out)[NumFingers][3])
	{
		const FTransform Axis = Handle(H, Radius, Tilt);
		const float Skin = FingerThickness * H.Length;
		const FVector Bend = ((H.K ^ H.F) | H.N) > 0.f ? H.K : -H.K; // gira os dedos dos nós para a palma
		static const int32 Max[3] = { 88, 105, 75 };
		for (int32 f = 0; f < NumFingers; ++f)
		{
			if (H.Finger[f][0] == INDEX_NONE) continue;
			for (int32 j = 0; j < 3; ++j) Out[f][j] = H.Ref[f][j];
			if (f == Thumb) continue;
			FVector End = H.Tip[f];
			for (int32 j = 0; j < 3; ++j)
			{
				const FVector A = Out[f][j].GetLocation(), B = j < 2 ? Out[f][j + 1].GetLocation() : End;
				int32 Deg = -10;
				while (Deg < Max[j] && ToAxis(A, A + FQuat(Bend, FMath::DegreesToRadians(Deg + 2.f)).RotateVector(B - A), Axis) >= Radius + Skin) Deg += 2;
				const FQuat Q(Bend, FMath::DegreesToRadians((float)Deg));
				for (int32 k = j; k < 3; ++k) Out[f][k] = Turn(Out[f][k], A, Q);
				End = A + Q.RotateVector(End - A);
			}
		}
		if (H.Finger[Thumb][0] == INDEX_NONE) return;
		// Polegar: a ponta vai ao lado oposto do cabo, perto do indicador (CCD com limite por junta).
		const FVector Z = Axis.GetUnitAxis(EAxis::Z);
		const FVector Target = Axis.GetLocation() + Z * (((Out[0][1].GetLocation() - Axis.GetLocation()) | Z) * 0.75f) + (H.N * 0.95f + H.F * 0.15f).GetSafeNormal() * (Radius + 2.3f * Skin);
		static const float Limit[3] = { 45.f, 40.f, 45.f };
		FQuat Total[3] = { FQuat::Identity, FQuat::Identity, FQuat::Identity };
		FVector End = H.Tip[Thumb];
		for (int32 Pass = 0; Pass < 12; ++Pass)
			for (int32 j = 2; j >= 0; --j)
			{
				const FVector A = Out[Thumb][j].GetLocation();
				FQuat Next = FQuat::FindBetweenVectors(End - A, Target - A) * Total[j];
				Next.EnforceShortestArcWith(FQuat::Identity);
				FVector Dir;
				double Angle;
				Next.ToAxisAndAngle(Dir, Angle);
				Next = FQuat(Dir, FMath::Min(Angle, (double)FMath::DegreesToRadians(Limit[j])));
				const FQuat Q = Next * Total[j].Inverse();
				Total[j] = Next;
				for (int32 k = j; k < 3; ++k) Out[Thumb][k] = Turn(Out[Thumb][k], A, Q);
				End = A + Q.RotateVector(End - A);
			}
	}

	void Hook(const FHand& H, FTransform (&Out)[NumFingers][3], FTransform& Axis)
	{
		static const float Curl[NumFingers][3] = { { 12, 62, 48 }, { 12, 62, 48 }, { 14, 62, 48 }, { 40, 70, 45 }, { 0, 0, 0 } };
		const FVector Bend = ((H.K ^ H.F) | H.N) > 0.f ? H.K : -H.K;
		FVector Sum = FVector::ZeroVector;
		int32 Num = 0;
		for (int32 f = 0; f < NumFingers; ++f)
		{
			if (H.Finger[f][0] == INDEX_NONE) continue;
			for (int32 j = 0; j < 3; ++j) Out[f][j] = H.Ref[f][j];
			// O polegar só cruza a palma, fora do caminho da corda.
			if (f == Thumb) { for (int32 k = 2; k >= 0; --k) Out[f][k] = Turn(Out[f][k], H.Ref[f][0].GetLocation(), FQuat::FindBetweenVectors(H.Tip[f] - H.Ref[f][0].GetLocation(), H.F * 0.75f + H.N * 0.5f + H.K * 0.25f)); continue; }
			for (int32 j = 0; j < 3; ++j)
			{
				const FVector A = Out[f][j].GetLocation();
				const FQuat Q(Bend, FMath::DegreesToRadians(Curl[f][j]));
				for (int32 k = j; k < 3; ++k) Out[f][k] = Turn(Out[f][k], A, Q);
			}
			if (f < 2) { Sum += Out[f][2].GetLocation(); ++Num; }
		}
		const FVector Joint = Num ? Sum / Num : H.F * (1.5f * H.Length);
		// A corda encosta no lado de dentro da última dobra: para trás, na direção do pulso.
		Axis = FTransform(FRotationMatrix::MakeFromZX(H.K, H.F).ToQuat(), Joint - H.F * (FingerThickness * 1.2f * H.Length));
	}

	float Clearance(const FHand& H, const FTransform (&Pose)[NumFingers][3], int32 f, int32 j, float Radius, float Tilt)
	{
		const FVector B = j < 2 ? Pose[f][j + 1].GetLocation() : (H.Ref[f][2].Inverse() * Pose[f][2]).TransformPosition(H.Tip[f]);
		return (ToAxis(Pose[f][j].GetLocation(), B, Handle(H, Radius, Tilt)) - Radius) / H.Length - FingerThickness;
	}
}
