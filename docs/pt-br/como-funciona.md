# Um suporte de brinquedo que marca pontos

[English](../en/how-it-works.md) · [Guia de montagem](guia-de-montagem.md)

![Depth Trainer](../images/hero.jpg)

O Depth Trainer é um suporte de parede para um brinquedo, com uma caixinha em cima. A caixa mede até onde o jogador vai, conta, cronometra e reage: com luz, com som, com a vibração de um segundo brinquedo como recompensa ou com uma punição. Quem comanda pode controlar tudo pelo celular.

É um brinquedo para adultos, com consentimento, que gostam de regras, metas e consequências.

## Como ele sabe

![Como ele mede](../images/how.jpg)

1. Um pequeno sensor abaixo da barra de luz emite luz infravermelha invisível (laser classe 1, a classe segura para os olhos).
2. A luz bate no corpo e volta. O tempo que ela leva dá a distância.
3. O brinquedo não é tocado nem modificado. Serve qualquer um que caiba no suporte.
4. A caixa transforma a distância em porcentagem e mostra em oito luzes.

Cada jogador calibra uma vez: lábios na ponta é 0 %, profundidade máxima é 100 %. Então 80 % significa 80 % *do que aquela pessoa consegue*, e não um número de centímetros.

![Em uso](../images/use.gif)

*Um cilindro liso e um disco transparente representam o brinquedo e o corpo. O aparelho de choque e o vibrador flutuam ao lado só para mostrar o que fazem. O primeiro movimento não chega à meta: as luzes piscam em vermelho como aviso e o aparelho dispara. Os dois seguintes chegam: as luzes ficam verdes e o vibrador vibra. O aviso foi encurtado aqui; na realidade ele dura três segundos.*

## Quatro jeitos de jogar

| Modo | A tarefa |
|---|---|
| Freeform (livre) | Nenhuma. Ele só conta |
| Reps (repetições) | Chegar à profundidade da meta um certo número de vezes |
| Endurance (resistência) | Somar tempo na profundidade da meta. Ele avisa a hora de subir e respirar |
| Pace (ritmo) | Acompanhar a batida |

Dois jogadores têm calibração, metas, recompensas e punições próprias, o que combina com casais que trocam de papel.

## Recompensa e punição

**As recompensas** vão para um vibrador: a cada movimento bom, depois de vários seguidos ou ao bater a meta. A caixa fala direto com brinquedos Satisfyer e Love Spouse.

**As punições** vão para um aparelho OpenShock na coxa: vibração, som ou choque. Cada uma é anunciada por três segundos, e o celular mostra um botão enorme de piedade, **Mercy**. Dá para cancelar na caixa ou no celular até o último instante. Força, duração e quantidade têm limite no firmware, e há um intervalo de 30 segundos entre duas punições.

A página do celular pode ser [testada sem a caixa](../../demo/index.html): baixe o projeto e abra o arquivo no navegador.

## O que aprendemos construindo

**O brinquedo que não obedecia.** Nosso Love Spouse obedecia ao celular, mas ignorava o ESP32, embora os dois enviassem exatamente a mesma mensagem. O motivo era a frequência: o brinquedo escuta um pouco ao lado do canal oficial. Sintonizar o rádio cerca de 300 kHz abaixo, só nesse canal, resolveu na hora. É só isso que a biblioteca ToyTuning faz.

**Movimentos rápidos contavam como erro.** Para estabilizar as leituras do sensor, a caixa fazia uma média. A 90 movimentos por minuto, essa média já não alcançava o pico verdadeiro. Na simulação, 70 % dos movimentos bons viravam erro. Agora ela usa bem menos média e descarta leituras absurdas isoladas.

**Uma peça de segurança que dava problema.** Um diodo deveria proteger a bateria da energia do USB. Provavelmente ele derrubava tanto a tensão que a caixa reiniciava quando o WiFi ligava. Ficamos sem ele. O preço é uma regra obrigatória: desligue a chave antes de conectar o USB.

**Um rádio, dois trabalhos.** Neste chip, WiFi e Bluetooth dividem a mesma antena. Enquanto a caixa procurava um brinquedo desligado, as atualizações falhavam. Agora ela para de procurar depois de dois minutos.

**Meça, não adivinhe.** Dois discos precisaram ser redesenhados porque julgamos a forma do brinquedo por fotos. O paquímetro resolveu.

## O que ele não faz

Ele não sabe se a pessoa está bem. Não mede respiração, dor nem consentimento. Isso é responsabilidade de quem está usando. Por isso, nunca jogue sozinho, e combine um sinal que funcione de boca cheia, como soltar um objeto que está na mão.

Quer um? Vá para o [guia de montagem](guia-de-montagem.md).
