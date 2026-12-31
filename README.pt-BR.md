# Depth Trainer (Public)

[English](README.md)

![Depth Trainer](docs/images/hero.jpg)

Firmware v1.1.4 (Public)

Um suporte de parede para brinquedo com uma caixinha eletrônica que mede a profundidade, conta movimentos e tempo e dá recompensas e punições. O controle é feito por três botões na caixa ou por uma página no celular. Para adultos, com consentimento.

![Em uso](docs/images/use.gif)

**Comece aqui:** [O que é e como funciona](docs/pt-br/como-funciona.md) · [Guia de montagem](docs/pt-br/guia-de-montagem.md)

**Experimente a página do celular sem a caixa:** baixe o projeto e abra `demo/index.html` no navegador. A página e os menus estão em inglês.

## O que ele faz
- **Modos:** livre, repetições, resistência e ritmo.
- **Dois jogadores,** cada um com calibração, metas, recompensas e punições próprias.
- **Recompensas** em um vibrador: Satisfyer ou Love Spouse direto da caixa, outros por xToys ou Intiface.
- **Punições** pelo OpenShock: vibração, som ou choque.

## O que tem aqui
| Pasta | Conteúdo |
|---|---|
| `firmware/` | Código Arduino, página do celular, biblioteca ToyTuning |
| `hardware/` | Pinos, fiação, peças, desenhos da placa (em inglês) |
| `case/` | Projetos OpenSCAD, arquivos STL, projetos do Orca |
| `demo/` | Página do celular com uma caixa simulada |
| `docs/` | Guias em português e inglês, imagens |

## Grave o firmware
1. Instale o pacote **esp32** no Arduino (usamos a versão 3.3.13).
2. Instale as bibliotecas (versões usadas): Adafruit SSD1306 2.5.18, Adafruit GFX 2.0.0, Adafruit BusIO 1.17.4, Adafruit NeoPixel 1.15.6, VL53L0X da Pololu 1.3.1, WebSockets de Markus Sattler 2.7.2, NimBLE-Arduino 2.6.0.
3. Copie `firmware/libraries/ToyTuning` para a pasta `libraries` do Arduino.
4. Placa **ESP32C3 Dev Module**, USB CDC On Boot **Enabled**, Partition Scheme **Minimal SPIFFS (1.9MB APP with OTA)**.
5. Abra `firmware/depth_trainer/depth_trainer.ino` e grave.

**Seus próprios nomes:** crie o arquivo `firmware/depth_trainer/names.h` com esta linha. O Git ignora esse arquivo.

    #define PLAYER_NAMES {"Nome 1", "Nome 2"}

A senha do WiFi, o token do OpenShock e o ID do xToys ficam só na caixa, nunca neste código.

## Segurança
- **Nunca use o aparelho de choque no pescoço nem no peito.** Aqui ele vai na coxa. Leia antes os avisos do fabricante.
- Nunca use sozinho. Combinem um jeito de parar que funcione sem falar.
- Toda punição avisa 3 segundos antes. Segurar o botão do meio, Stop ou Mercy cancela. Há um intervalo de 30 segundos e um limite de 5 por sessão. A força vai até 60 de 100 e a duração até 1,5 segundo.
- Choques acima da força 5 esperam o jogador sair do brinquedo, porque um espasmo com o brinquedo fundo pode machucar.
- **Desligue a caixa antes de conectar o USB no ESP32.** Não há diodo: com a chave ligada, o USB joga 5 V na bateria. A caixa dá um alarme, mas não consegue cortar a energia.
- Deixe a caixa desligada enquanto carrega.

## Situação atual
- A v1.1.4 (Public) foi compilada e a página foi testada no navegador. Ainda não rodou na caixa.
- Com o Satisfyer ligado direto, deixe xToys e Intiface desligados. Com o xToys ligado, a página ficou inacessível por alguns minutos. A causa não é conhecida.
- A conexão com o OpenShock não verifica o certificado do servidor.
- O disco de ventosa serve para qualquer brinquedo com ventosa. O disco "glitter" é um exemplo para um brinquedo e pode não servir no seu.

## Créditos
Este projeto se apoia no trabalho que outras pessoas compartilharam: Buttplug / Intiface, MuSe-Protocol, LVS-Gateway, OpenShock e os autores das bibliotecas. Links e detalhes no [README em inglês](README.md#credits).

## Licença
Você pode montar, modificar e compartilhar, mas não ganhar dinheiro com isso. Código: PolyForm Noncommercial 1.0.0. Caixa, hardware e documentos: CC BY-NC-SA 4.0. Veja `LICENSE.md` (em inglês; os textos completos é que valem).
