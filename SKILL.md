---
name: pegada-armas-ue
description: Posiciona as mãos do personagem em armas, ferramentas, arcos, varas e escudos na Unreal, em 1ª e 3ª pessoa, com uma pose medida no esqueleto e um script que acha o cabo de cada malha e grava o encaixe (socket). Use sempre que a mão estiver errada num item (pega na lâmina, dedos atravessam ou flutuam, arma torta ou virada, braço congelado ao andar em 3ª pessoa, arco sem puxar a corda), ao adicionar qualquer arma ou ferramenta nova, ou quando falarem em pegada, empunhadura, grip, hand IK, weapon socket ou "a mão não encosta", mesmo sem citar a skill.
---

# Pegada de armas (Unreal)

Três peças separadas. Descubra em qual está o defeito antes de mexer, porque ajustar números à mão numa arma esconde o erro das outras.

| Peça | Responde por | Onde |
|---|---|---|
| Pose da mão | dedos, polegar, palma | `assets/KZGripPose.*`: medida na pose de referência, fecha até encostar no raio do cabo |
| Encaixe da malha | onde pegar, para onde a arma aponta | socket `Pega`, gravado por `scripts/encaixar_armas.py` |
| Movimento do braço | quem leva a mão até lá | clipe ou IK (`assets/KZAnimInstance.*`) |

Os arquivos em `assets/` são de um projeto que funciona (prefixo `KZ`, UE 5.9): adapte nomes e ossos. Se o projeto já tem equivalentes, melhore os dele em vez de copiar.

## Do sintoma à causa

| Sintoma | Causa provável | Correção |
|---|---|---|
| Mão na lâmina ou na guarda | encaixe alto demais, ou cabo menor que a mão | rode `--ver`; se a mão (≈9,4 cm) não cabe no cabo, aumente `comprimento` |
| Arma de cabeça para baixo ou gume para trás | a forma não diz qual lado é a cabeça | opção `ponta` ou `vira` |
| Dedos atravessam ou flutuam | raio errado (tag do socket) ou escala da mão ignorada | confira o raio; converta cm para a unidade do osso |
| Braços duros ou erguidos ao andar em 3ª pessoa | o corpo usa os alvos da câmera de 1ª pessoa | prenda o item ao osso da mão e deixe o clipe mover o braço |
| Item treme ou atrasa um quadro em 3ª pessoa | item posicionado por código atrás do osso | prenda ao osso, não siga a posição dele |
| Pulso virado do avesso | haste quase paralela ao antebraço | abra o cotovelo (polo) e dê a direção dos nós dos dedos (`Forward`) |
| Parou de funcionar depois de reimportar | reimportar apaga os sockets | rode o script de novo; tenha um teste que cobre isso |

## Fluxo para uma arma nova ou errada

1. **Descreva a arma** em `armas.json` (formato no topo do script). `comprimento` é o tamanho real em cm e define a escala no jogo.
2. **Veja antes de gravar.** Exporte a malha para `.obj` e rode `python scripts/encaixar_armas.py armas.json --ver saida.png`. A faixa azul é a mão: ela tem de ficar inteira no cabo, antes da guarda, da amarração ou da lâmina. Isso leva segundos; descobrir o mesmo no jogo leva minutos.
3. **Grave** com o jogo e o editor fechados (senão o asset não salva):
   `UnrealEditor-Cmd <projeto> -run=pythonscript -script="<skill>/scripts/encaixar_armas.py armas.json" -unattended -nosplash`
   O `u.log` não sai no terminal: procure as linhas `ENCAIXE` no log do projeto. No Git Bash, use `MSYS_NO_PATHCONV=1`.
4. **Prenda pelo inverso do encaixe**: `item = Encaixe⁻¹ × Cabo na mão`. Uma pose serve a todas as armas; nada de offset por arma.
5. **Confira em movimento.** Pose parada engana. Fotografe em 1ª pessoa parado e em uso, e em 3ª pessoa de frente, em duas fases do passo e correndo.

## 1ª e 3ª pessoa são problemas diferentes

Em 1ª pessoa o item manda: ele fica preso à câmera e o IK leva a mão ao cabo. Em 3ª pessoa **o corpo manda**: o item fica preso à mão e o clipe move o braço. Usar os alvos da câmera no corpo inteiro congela os braços na altura dos olhos enquanto as pernas andam.

Em 3ª pessoa, ligue o IK só onde o clipe não serve, com entrada e saída suaves (≈0,15 s):

| Item | Andando | Em uso |
|---|---|---|
| Espada, faca, machado, martelo | clipe | clipe de ataque |
| Lança, vara, tocha, escudo | IK preso ao **peito** (a posição acompanha o tronco, só 25% da inclinação) | IK pela direção do olhar |
| Arco | clipe, na mão esquerda | IK nas duas mãos |

- Com o item preso ao osso, use inclinação fixa na palma. Se ela mudar por quadro, a arma sai do alvo.
- Um componente vazio por mão (`GripRoot`), do qual o item é filho, permite trocar de câmera mudando só um pai.
- Esconda e mostre os filhos junto com o corpo (morte, cenas).

## Casos especiais

Leia `references/pegadas.md` ao mexer em faca, arco, vara ou escudo, ou ao ajustar a pose: tem as medidas, a anatomia e as fontes. O essencial:

- **Faca**: a mão inteira atrás do começo da lâmina. Se não couber, o modelo está pequeno.
- **Arco (destro)**: arco na mão **esquerda**; a direita puxa com três dedos em **gancho**, corda na última dobra e não na palma; flecha entre o indicador e o médio, pelo lado esquerdo do arco. A corda não pode vir na malha: desenhe-a dos pontos `Corda1`/`Corda2` até a mão.
- **Vara**: polegar por cima, palma para dentro, cotovelo aberto; pescando, a outra mão entra logo acima.
- **Escudo**: a mão segura uma alça e o antebraço passa na outra.

## Pronto quando

- `python scripts/encaixar_armas.py --teste` imprime `ok`;
- há teste automático de que toda arma tem o socket, com raio plausível (0,4 a 3 cm), e de que os dedos encostam sem atravessar;
- as fotos do passo 5 foram olhadas, não só geradas.
