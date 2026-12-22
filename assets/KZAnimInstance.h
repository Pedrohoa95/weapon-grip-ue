#pragma once

#include "CoreMinimal.h"
#include "Animation/AnimSingleNodeInstance.h"
#include "KZAnimInstance.generated.h"

class UAnimSequence;

// Braço guiado por IK: a palma vai ao cabo (espaço do componente, Z para a cabeça da arma) e o cotovelo para o lado do polo.
struct FKZArmIK
{
	bool bOn = false;
	FTransform Grip;
	FVector Pole = FVector::ZeroVector;
	float Radius = 0.f;                    // do cabo, em unidades do componente
	FVector Forward = FVector::ZeroVector; // para onde apontam os nós dos dedos; zero: seguem o antebraço
	bool bHook = false;                    // mão da corda do arco: dedos em gancho no lugar da pegada
	bool bHeld = false;                    // o item está preso ao osso da mão: inclinação fixa, a mesma do encaixe
	bool bChest = false;                   // o alvo acompanha o peito do clipe (tocha, escudo e hastes andando)
	float Speed = 0.f;                     // entrada e saída suaves, por segundo; 0 na hora
};

// Toca um clipe por vez, como o nó único da engine, mas cada troca sai da pose atual e chega à nova aos poucos.
UCLASS(Transient, NotBlueprintable)
class UKZAnimInstance : public UAnimSingleNodeInstance
{
	GENERATED_BODY()
public:
	void Play(UAnimSequence* Seq, bool bLoop, float Fade);
	void SetArmIK(bool bRight, const FKZArmIK& IK);
	void SetToolRadius(float Radius, bool bRight = true); // sem IK: o clipe move o braço e a mão só fecha no item preso a ela; 0 solta
protected:
	virtual FAnimInstanceProxy* CreateAnimInstanceProxy() override;
};
