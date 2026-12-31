# Guia de montagem

[English](../en/build-guide.md) · [O que é e como funciona](como-funciona.md) · [Pinos e fiação (em inglês)](../../hardware/README.md)

![O Depth Trainer pronto](../images/hero.jpg)

Você precisa de noções de solda, um multímetro e uma impressora 3D. Reserve um fim de semana, a maior parte dele só imprimindo.

> **Três regras que protegem você e a caixa**
> 1. **Desligue a chave antes de conectar o USB no ESP32.** Não há diodo: com a chave ligada, o USB joga 5 V direto na bateria.
> 2. Baterias de lítio pegam fogo se entrarem em curto, forem perfuradas ou ligadas ao contrário. Confira a polaridade com o multímetro; a cor do conector não é garantia.
> 3. O aparelho de choque vai na coxa, nunca no pescoço nem no peito.

## 1. O que comprar

| Peça | Qtd. | Detalhes |
|---|---|---|
| ESP32-C3 SuperMini | 1 | Com barras de pinos |
| Sensor VL53L0X (GY-530) | 1 | |
| OLED 0,91", 128x32, SSD1306, I2C | 1 | |
| Barra WS2812 com 8 LEDs | 1 | Cerca de 55 x 10 mm |
| Botões 6x6 mm | 3 | |
| Buzzer passivo | 1 | Cerca de 22 mm de diâmetro |
| Chave deslizante | 1 | Corpo de cerca de 13 x 6,7 mm |
| Carregador TP4056 com proteção, USB-C | 1 | Com B+/B- e OUT+/OUT- |
| Bateria LiPo 602030, 300 mAh, com proteção própria | 1 | |
| Resistores | 2 de 1M, 1 de 4,7k | |
| Capacitores cerâmicos de 100 nF | 2 | Marcados 104 |
| Placa perfurada 50 x 70 mm, 24 x 18 furos | 1 | Ilhas separadas, sem trilhas |
| Barras de pinos fêmea | 2 de 8 pinos | Cerca de 8,3 mm de altura |
| Barra de pinos macho | 17 pinos | |
| Fios Dupont | 17 | Fêmea em uma das pontas |
| Ventosas de 53 mm com cabeça de cogumelo | 4 | |
| Parafusos autoatarraxantes com arruela, 3,6 x 13 mm | 2 | Cabeça de cerca de 9 mm |
| Parafusos M2 de cabeça escareada, cerca de 6 mm | 8 | |
| Disco de acrílico, 99 mm, cerca de 1,7 mm de espessura | 1 | Para o disco de ventosa |

Para as punições, você precisa também de um hub e um aparelho OpenShock. Para as recompensas, de um vibrador compatível. Os dois são opcionais: a caixa funciona sem eles.

## 2. Imprima as peças

![Peças impressas](../images/printed.jpg)

| Nº | Peça | Arquivo em `case/stl` |
|---|---|---|
| 1 | Placa de parede | Plate v3 - screw hooks |
| 2 | Caixa | Box tub v8 |
| 3 | Tampa | Box lid v7b |
| 4 | Disco de ventosa | Dial v3 - suction - print face down |
| 5 | Suporte dos botões | Button carrier v8 |
| 6 | Capas dos botões | Button caps x3 |
| 7 | Janela branca | LED diffuser 1.0 mm |
| 8 | Buchas dos parafusos | Screw collars |

- Usamos ABS a 250 °C com mesa a 100 °C, camadas de 0,2 mm, 5 paredes e nenhum suporte. As configurações completas estão em `case/orca`.
- Imprima a janela em **PLA branco**, para espalhar a luz.
- As peças ficam na mesa como na imagem. A tampa vai com a frente para baixo.

### O disco que segura o brinquedo

![Disco de ventosa e disco de exemplo](../images/dials.jpg)

1. **Disco de ventosa, o que você deve imprimir.** Um disco de acrílico oferece uma superfície lisa e plana para qualquer brinquedo com ventosa. Imprima o arquivo `Dial v3 - suction - print face down`, retire a grade fina de suporte e cole o disco de acrílico de 99 mm no rebaixo. Espere a cola curar por completo antes de usar.
2. **Disco "glitter", só um exemplo.** Ele prende a base de um brinquedo específico: redonda, com 62 mm de largura e um pescoço de 36,5 mm logo acima. **Provavelmente não serve no seu.** Use como ponto de partida para o seu próprio.

**Para fazer um disco sob medida:** meça o brinquedo com um paquímetro: largura da base, espessura da borda, pescoço e corpo. Depois ajuste o perfil `prof_glit` em `toy_base_v3.scad`. Não julgue a forma por fotos; esse erro nos custou dois redesenhos.

## 3. Ajuste o carregador para a bateria pequena

Um TP4056 novo normalmente carrega a 1 A. É demais para uma bateria de 300 mAh.

Encontre o resistor pequeno ligado ao pino 2 do chip (em geral marcado 122, ou seja, 1,2k) e troque por um de **4,7k**. A corrente de carga cai para cerca de 255 mA.

**Confira:** meça a tensão sobre o resistor novo enquanto uma bateria descarregada carrega. O certo é cerca de 1 V.

## 4. Grave o firmware

Faça isso primeiro, com o ESP32 ainda solto na bancada. Siga "Grave o firmware" no [README](../../README.pt-BR.md).

Sem as outras peças, o monitor serial (115200) mostra `oled=0 sensor=0`. É normal.

Depois, a porta USB do ESP32 fica dentro da caixa fechada de propósito. A partir daí, as atualizações são por WiFi.

## 5. Solde a placa

![Placa principal](../images/carrier.jpg)

Todos os módulos se encaixam nesta placa, então dá para trocar uma peça sem soldar. Os furos têm nome de letra e número. **No verso, as letras ficam invertidas.**

1. **Soquetes:** solde as barras fêmea em C1-C8 e I1-I8. Deixe o ESP32 encaixado enquanto solda, para ficarem retas. A porta USB aponta para a linha 1.
2. **Resistores:** 1M de A12 a A8 e 1M de A7 a A2.
3. **Pinos:** coloque as barras macho como no [desenho da frente](../../hardware/images/carrier-front.png).
4. **Pontes de solda:** una J9-O9, L11-M11, L1-M1, N2-O2, A7-A8-C8 e A2-C2.
5. **Fios no verso:** são nove, um de cada vez. Teste a continuidade de cada um antes do próximo.

![Verso da placa](../../hardware/images/carrier-back.png)

| Cor no desenho | Liga | Função |
|---|---|---|
| Preto | C2 a J9 | GND |
| Vermelho | C3 a L11 | 3,3 V |
| Marrom | C4 a L13 | Botão direito |
| Rosa | C5 a L15 | Buzzer |
| Roxo | C7 a L17 | Botão esquerdo |
| Azul | I1 a L1 | SDA |
| Amarelo | I2 a N2 | SCL |
| Verde | I6 a L6 | Dados dos LEDs |
| Ciano | I7 a N7 | Botão do meio |

6. **Capacitores no verso:** um de C2 a C3, outro de A2 a A7.

![Capacitores](../../hardware/images/step-capacitors.png)

**Confira antes de continuar** (multímetro no bipe, nada encaixado):

| Entre | O certo é |
|---|---|
| C2 (GND) e C3 (3,3 V) | Silêncio |
| C2 (GND) e C1 (5 V) | Silêncio |
| As duas pontas de cada fio | Bipe |
| Pinos vizinhos de cores diferentes | Silêncio |

Um bipe muito curto em um capacitor é só ele carregando.

## 6. Ligue a energia

![Fios de energia](../../hardware/images/step-power-wires.png)

1. OUT+ do carregador em **A12** e no pino do **meio** da chave.
2. Um pino lateral da chave em **C1** e em **O13**.
3. OUT- do carregador em **O9**.
4. Chave desligada, ESP32 e módulos desencaixados. Meça a polaridade da bateria e solde-a em B+ e B- **por último**.

### Teste de tensão
Deixe tudo desencaixado. Ponta preta em J9:

| Chave | Ponta vermelha em | Deve mostrar |
|---|---|---|
| Desligada | A12 | Tensão da bateria, 3,7 a 4,2 V |
| Desligada | C1 | 0 V |
| Desligada | C8 | Cerca de metade da bateria |
| Ligada | C1 e O13 | Tensão da bateria |
| Ligada | C3 | Cerca de 0 V |

Deixe ligada por um minuto. Nada pode esquentar. Se esquentar, desligue e procure um curto.

## 7. Monte a caixa

![Dentro da caixa](../images/inside.jpg)

| Nº | Peça |
|---|---|
| 1 | ESP32-C3 |
| 2 | Placa principal |
| 3 | Bateria, sobre fita de espuma de 1 mm |
| 4 | Carregador, com o USB-C para baixo |
| 5 | Buzzer, no berço |
| 6 | Chave |
| 7 | Botões e suporte |

1. **Chave desligada.** Encaixe a chave no lugar. Coloque o carregador com o USB-C alinhado à abertura.
2. Passe as capas dos botões pelos furos, por dentro. Encaixe os botões no suporte e prenda-o com dois parafusos M2 por fora.
3. Prenda a placa com quatro parafusos M2.
4. Na tampa, coloque primeiro a janela branca e depois a barra de LEDs. Em seguida, a tela e o sensor. Um pouco de cola quente nas bordas basta. **Mantenha a lente do sensor limpa e livre.**
5. Encaixe tudo:

| Módulo | Pinos |
|---|---|
| Tela | GND J9, VCC L11, SCL N2, SDA L1 |
| Sensor | VIN M11, GND K9, SCL O2, SDA M1 |
| Botões | Esquerdo L17, meio N7, direito L13, comum L9 |
| Barra de LEDs, lado IN | +5V O13, GND M9, DIN L6 |
| Buzzer | + L15, - O9 |

**Atenção:** a tela começa com GND e o sensor com VIN. Siga os nomes impressos, não a posição.

6. Ligue. A tela mostra a versão. Se a tela ficar apagada, desligue na hora e confira os encaixes.
7. Feche a tampa: encaixe em cima e coloque dois parafusos M2 por baixo.

## 8. Como tudo se encaixa

![Vista explodida](../images/exploded.jpg)

| Nº | Peça | Nº | Peça |
|---|---|---|---|
| 1 | Ventosas | 7 | Placa com ESP32, carregador ao lado |
| 2 | Placa de parede | 8 | Bateria |
| 3 | Dois parafusos, os ganchos da caixa | 9 | Tela, barra de LEDs, sensor |
| 4 | Disco | 10 | Tampa |
| 5 | Caixa | 11 | Janela branca |
| 6 | Botões, suporte e capas | | |

## 9. Fixe na parede

![Verso com as ventosas](../images/back.jpg)

1. Coloque os dois parafusos com arruela na placa, pela frente, cada um com uma bucha impressa. Use a altura de bucha que segura a caixa sem folga. Corte as pontas rente ao verso.
2. Pressione as quatro ventosas em azulejo ou vidro liso e limpo. Encaixe a placa nas cabeças e puxe para baixo até o clique.
3. Pendure a caixa nos dois parafusos e empurre para baixo.
4. Encaixe o disco na marca estreita (imagem, 1) e gire no sentido horário até a marca larga (2), até o clique.

5. Pressione a ventosa do brinquedo no acrílico. Se usar um disco sob medida, passe o brinquedo por ele antes de encaixar.

![Disco aberto e travado](../images/lock.jpg)

**Puxe com força, com a mão, antes de cada uso.** Ventosas soltam sem aviso em superfícies ásperas ou úmidas.

## 10. Primeira vez

A página do celular e os menus da caixa estão em inglês.

1. Na caixa, abra **Remote** e aperte o botão do meio. Ela cria a rede `DepthTrainer` e mostra a senha.
2. Conecte o celular a essa rede e abra `http://192.168.4.1`. Usuário `admin`, mesma senha.
3. Em **Connect**, informe o WiFi da sua casa. Depois do reinício, abra `http://depthtrainer.local`.
4. **Recompensas:** escolha Satisfyer ou Love Spouse. No caso do Satisfyer, feche o aplicativo dele, toque em Pair e segure o botão do brinquedo por cerca de 4 segundos.
5. **Punições:** informe o token do OpenShock e o ID do aparelho. O botão de teste só vibra.
6. **Calibre** cada jogador (Calibrate): uma vez com os lábios na ponta, outra na profundidade máxima. A diferença precisa ser de pelo menos 3 cm.

Comece com vibração, não com choque. Se for usar choque, comece na força 1.

## Se algo der errado

| O que acontece | Causa provável |
|---|---|
| Tela, luzes ou botões mortos | Solda ruim. Foi o nosso defeito mais comum |
| Reinicia quando o WiFi liga | Bateria fraca, ou algo entre a bateria e o ESP32 derrubando a tensão |
| `SENSOR MISSING` ou `SENSOR LOST` | Encaixe, ou SCL e SDA trocados |
| A página abre na rede da caixa, mas não em casa | Tente o endereço mostrado em Remote |
| A página some com um Satisfyer conectado | Desligue xToys e Intiface. O menu Remote mostra quantas vezes aconteceu |
| O brinquedo Love Spouse não reage | Falta a biblioteca ToyTuning na compilação |
| Luz vermelha piscando e alarme | O USB está conectado com a chave ligada. Tire na hora |
