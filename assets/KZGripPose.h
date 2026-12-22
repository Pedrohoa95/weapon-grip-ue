#pragma once

#include "CoreMinimal.h"

struct FReferenceSkeleton;

// Pose de pegada: a mesma mão fechada serve a qualquer cabo. Sai da pose de referência do esqueleto (medida uma vez) e do raio do cabo;
// os dedos dobram até encostar nele. Tudo no espaço do osso da mão, então vale para o Pedro e para os corpos da Mixamo.
namespace KZGrip
{
	constexpr int32 NumFingers = 5; // indicador, médio, anelar, mínimo, polegar
	constexpr float MinTilt = 8.f, MaxTilt = 22.f; // inclinação do cabo na palma, em graus; além disso o indicador solta do cabo

	constexpr float HeldTilt = 12.f; // inclinação fixa de quem leva o item preso ao osso da mão

	struct FHand
	{
		int32 Bone = INDEX_NONE;                 // osso da mão no esqueleto
		int32 Finger[NumFingers][3];             // ossos dos dedos (INDEX_NONE se o modelo não tem)
		FTransform Ref[NumFingers][3];           // pose de referência
		FVector Tip[NumFingers];                 // ponta de cada dedo
		FVector K, F, N;                         // lado do polegar, nós dos dedos, frente da palma
		float Length = 0.f;                      // do pulso ao nó do dedo médio
		bool IsValid() const { return Length > 0.f; }
	};

	FHand Measure(const FReferenceSkeleton& Skeleton, bool bRight);
	// Onde o cabo passa na mão: origem no eixo do cabo, Z para a cabeça da arma, X para os nós dos dedos (onde vai o gume).
	FTransform Handle(const FHand& Hand, float Radius, float Tilt = 12.f);
	// Dedos fechados no cabo. Out: transformações no espaço da mão.
	void Close(const FHand& Hand, float Radius, float Tilt, FTransform (&Out)[NumFingers][3]);
	// Mão que puxa a corda: indicador, médio e anelar em gancho, corda na última dobra (não na palma).
	// Axis: a corda, Z para o polegar, com a origem entre o indicador e o médio, onde fica a flecha.
	void Hook(const FHand& Hand, FTransform (&Out)[NumFingers][3], FTransform& Axis);
	// Distância da superfície do dedo à do cabo, em comprimentos de mão (negativa: atravessou). Para o teste.
	float Clearance(const FHand& Hand, const FTransform (&Pose)[NumFingers][3], int32 Finger, int32 Joint, float Radius, float Tilt);
}
