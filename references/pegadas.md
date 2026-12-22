# Medidas e referências de pegada

Os valores marcados *(projeto)* foram ajustados olhando fotos do jogo; os demais vêm das fontes no fim.

## Eixos da mão

Medidos na pose de referência, no espaço do osso da mão. Assim a mesma conta serve a esqueletos diferentes (UE, Mixamo).

- **K**: lado do polegar (do mínimo para o indicador). **F**: do pulso aos nós dos dedos, perpendicular a K. **N**: frente da palma (direita `F × K`, esquerda `K × F`).
- **L**: do pulso ao nó do dedo médio. Tudo é proporcional a L, nunca em cm fixos.

## Pegada de força (espada, faca, ferramentas) *(projeto)*

- Eixo do cabo em `F·0,86L + N·(0,15L + raio)`.
- O cabo cruza a palma em diagonal: 8 a 22°. Com 35° o indicador solta.
- Meia espessura do dedo: 0,078 L. Cada falange gira até ficar tangente ao cabo; o polegar fecha do lado oposto.
- Largura da mão fechada: ≈9,4 cm num adulto, mais 0,6 cm de folga até a guarda ou a lâmina.
- 70% da torção do pulso vai para o antebraço, senão a malha torce como pano.

Diâmetro: estudos põem o melhor cabo entre 25 e 40 mm, e a força cai acima de ≈38 mm [1][2]. Raio muito fora de 1,2 a 2 cm merece desconfiança: ou a escala está errada, ou é haste fina (arco, vara, lança), onde é normal.

## Faca

O começo da lâmina é a primeira fatia, a partir do miolo do cabo, em que a arma engrossa mais de 12% e continua assim. Pega amarração, guarda e lâmina. Um limite fixo de "cabo com até 14 cm" já falhou: incluía a amarração e deixava o indicador na pedra.

## Arco (destro)

- Mão do arco: a força fica na base do polegar, os nós a uns 45° do arco, dedos relaxados [3]. No jogo a pegada fechada comum com raio pequeno passa bem.
- Puxada mediterrânea: indicador acima da flecha, médio e anelar abaixo; flecha do lado esquerdo do arco; pulso reto, os dedos só seguram a corda [4].
- Gancho *(projeto)*: graus por junta 12/62/48 nos três dedos, mínimo recolhido, polegar cruzando a palma. A origem do gancho fica entre indicador e médio.
- Âncora no queixo: em 3ª pessoa puxe ≈36 cm. Em 1ª pessoa, só ≈13 cm: a mão no queixo encheria a tela.
- Braço do arco: não ponha o alvo além do alcance (≈60 cm à frente dos olhos num corpo de 1,80 m); o IK estica o braço.
- Arco inclinado ≈12° ao mirar. Em repouso, gire-o para a corda não cruzar o antebraço.

## Vara de pesca

- Polegar por cima e dedos em volta; antebraço acompanhando a vara; segurar sem apertar [5].
- A vara não segue a linha do antebraço: deixe pelo menos ≈35° entre os dois, ou o pulso passa do limite *(projeto)*.
- Mão a ≈19 cm da base numa vara de 2,1 m; a segunda, 13 cm acima. Em 1ª pessoa abaixe tudo ≈11 cm ao pescar, para o braço não tapar a boia.

## IK de dois ossos

- O alvo é o **cabo**, não o pulso. O pulso sai da pose, e como ele depende do antebraço, repita umas 4 vezes.
- O polo (Joint Target) decide para onde o cotovelo dobra; o esticamento é opcional e tem limite [6].
- Item preso à mão direita e IK só na esquerda é o arranjo mais citado na comunidade; seguir um socket por código costuma atrasar um quadro [7].

## Fontes

1. Ergonomia de cabos, notas de Cornell: https://www.ergo.human.cornell.edu/studentdownloads/DEA3250pdfs/grips.pdf (lida só pelo resumo da busca)
2. Seo et al., 2008: https://pmc.ncbi.nlm.nih.gov/articles/PMC6774193 (o limite de 38 mm é citado de trabalho anterior)
3. Archery 360, Grip: https://archery360.com/2019/05/08/form-breakdown-grip
4. Bow draw: https://en.wikipedia.org/wiki/Bow_draw (a corda na última dobra e a âncora no queixo não constam ali; são prática comum, sem fonte conferida)
5. Texas Parks & Wildlife, Casting: https://tpwd.texas.gov/publications/pwdpubs/media/pwd_bk_k0700_0639_casting.pdf e guias de pesca (lidos só pelo resumo da busca)
6. Epic, Two Bone IK: https://dev.epicgames.com/documentation/en-us/unreal-engine/animation-blueprint-two-bone-ik-in-unreal-engine
7. Fórum da Epic: https://forums.unrealengine.com/t/weapons-and-hand-placement/12801 (lido só pelo resumo da busca)
