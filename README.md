# ⏰ Mini Relógio ATtiny88

Relógio de mesa com **hora, data, temperatura e umidade**, **mínima e máxima do dia**, **alarme** e **timer** (contagem regressiva), feito com um **ATtiny88**, um módulo **Tiny RTC I2C**, um **LCD 0802A** (8 colunas x 2 linhas) e um sensor **DHT22**, em uma placa **MH-ET LIVE Tiny88** (ATtiny88 a 16 MHz, com USB). O backlight fica **apagado (ou bem fraco, se você quiser)** e aumenta o brilho por alguns segundos ao apertar um botão, como em um relógio de pulso. Dois botões fazem a troca de tela e o **ajuste de hora e data**. Feito na **IDE do Arduino** com o pacote de placas **mhetlive**.

![MCU](https://img.shields.io/badge/MCU-ATtiny88-blue)
![IDE](https://img.shields.io/badge/IDE-Arduino-00979D)
![Display](https://img.shields.io/badge/LCD-0802A%20(8x2)-green)
![RTC](https://img.shields.io/badge/RTC-Tiny%20RTC%20I2C-orange)
![Sensor](https://img.shields.io/badge/sensor-DHT22-lightgrey)
![Versão](https://img.shields.io/badge/vers%C3%A3o-1.7-success)
![Licença](https://img.shields.io/badge/licen%C3%A7a-MIT-lightgrey)

> Projeto feito para **aproveitar módulos comprados baratos em um saldo**: nenhuma peça extra além de dois botões, alguns resistores e fios.

> ✅ **Status:** versão 1.7 **compilada e funcionando no hardware**, com mínima e máxima, alarme e timer ligados ao mesmo tempo (90% da flash).

<!-- Adicione fotos da montagem em docs/img/ e referencie aqui, por exemplo:
![Relógio montado](docs/img/relogio.jpg)
![Ligação na protoboard](docs/img/protoboard.jpg)
-->

---

## 📑 Sumário

1. [Recursos](#-recursos)
2. [Como funciona](#-como-funciona)
3. [Materiais](#-materiais)
4. [Esquema de ligação](#-esquema-de-ligação)
5. [Instalação](#-instalação)
6. [Gravando no ATtiny88](#-gravando-no-attiny88)
7. [Como usar](#-como-usar)
8. [Personalização no código](#-personalização-no-código)
9. [Memória do ATtiny88](#-memória-do-attiny88)
10. [Cuidados](#-cuidados)
11. [Solução de problemas](#-solução-de-problemas)
12. [Estrutura do repositório](#-estrutura-do-repositório)
13. [Histórico de versões](#-histórico-de-versões)
14. [Ideias futuras](#-ideias-futuras)
15. [Créditos e licença](#-créditos-e-licença)

---

## ✨ Recursos

**Telas**
- **Linha 1:** sempre a hora, no formato `12:34:56` (cabe exatamente nas 8 colunas).
- **Linha 2:** o botão B percorre estas telas:
  - **data** (`25/10/26`);
  - **temperatura** (`T:24.5C`) e **umidade** (`U:58.0%`);
  - **alarme** (`Alm07:30` ou `Alm Off`);
  - **mínima e máxima do dia** de temperatura e umidade (`Tmin24.1`, `Tmax29.4`, `Umin55.0`, `Umax72.3`);
  - **timer** (`Tm 05:30`), só quando ele está contando.
- Se o DHT22 falhar, a linha mostra `T:--` ou `U:--` e mantém a última leitura boa quando ela volta.
- Depois de **30 segundos** sem apertar botões, a linha 2 **volta sozinha para a data** (ou para o timer, se ele estiver contando).

**Mínima e máxima do dia**
- A cada leitura boa do DHT22, o programa guarda o menor e o maior valor de temperatura e de umidade.
- Tudo é **zerado quando a data muda** (à meia-noite). Os valores ficam na RAM, então também zeram se o relógio for desligado.

**Alarme**
- Um alarme diário em hora e minuto, ligado ou desligado pelo menu. A configuração fica na **EEPROM** e não se perde ao desligar.
- Ao chegar a hora, o **buzzer toca em dois bipes curtos repetidos** e o **backlight pisca** por até 60 segundos. A linha 2 mostra `ALARME!` piscando. **Qualquer botão** desliga o toque.
- Sem buzzer, o alarme continua funcionando com a tela e o backlight.

**Timer**
- Contagem regressiva de até 99 minutos e 59 segundos, ajustada pelo menu. Ao confirmar, ele começa a contar e a linha 2 passa a mostrar o tempo restante.
- A contagem usa os segundos do **RTC**, então não atrasa por causa das leituras do sensor.
- Ao zerar, toca como o alarme (por até 30 segundos) e mostra `TIMER!`. Ajustar `00:00` cancela o timer.

**Backlight estilo relógio de pulso (com PWM)**
- Em repouso, o backlight fica no **brilho mínimo** (que pode ser 0, ou seja, apagado, ou um valor bem fraco, para ficar sempre aceso).
- **Qualquer clique** em um botão leva o backlight ao **brilho máximo** por 5 segundos, e depois ele volta ao mínimo.
- Os dois brilhos (mínimo e máximo, de 0 a 10) são **ajustados no próprio relógio**, pelo menu, e ficam guardados na **EEPROM**.
- Durante os ajustes, o backlight fica no brilho máximo (ou mostra ao vivo o nível que você está ajustando).

**Ajuste de hora e data**
- Segurar o botão A por 1,5 s entra no ajuste: **hora, minuto, dia, mês e ano**.
- O botão B incrementa o valor (segurando, repete) e o botão A avança para o próximo campo.
- O último campo salva no RTC. Segurar A de novo **cancela** sem salvar, e 30 s sem tocar nos botões também cancelam.
- O dia é limitado ao tamanho do mês, inclusive em ano bissexto (2000 a 2099).

**Hardware e código**
- A hora é mantida pelo **Tiny RTC** com bateria, então não se perde ao desligar o relógio.
- **Sem bibliotecas externas:** o LCD (HD44780 em 4 bits), o I2C do RTC e a leitura do DHT22 são feitos por funções próprias, para economizar flash.
- Não usa `snprintf` nem `float`, que ocupam muito espaço no AVR.
- Os recursos opcionais (mínima e máxima, alarme e timer) vêm **todos ligados** e podem ser desligados no começo do `.ino`.
- Se o RTC não responder, o display mostra `Sem RTC`.

---

## 🧭 Como funciona

```mermaid
flowchart LR
  RTC["Tiny RTC I2C<br/>(hora e data)"] -->|"I2C: SDA, SCL"| MCU["ATtiny88"]
  DHT["DHT22<br/>(temperatura e umidade)"] -->|"1 fio de dados"| MCU
  BA["Botão A<br/>(luz / avança / ajuste)"] --> MCU
  BB["Botão B<br/>(troca tela / + / menu)"] --> MCU
  MCU -->|"modo 4 bits"| LCD["LCD 0802A<br/>8x2"]
  MCU -->|"pino 9 (PWM)"| LUZ["Backlight"]
  MCU -->|"pino 16"| BUZ["Buzzer<br/>(alarme e timer)"]
```

| Tarefa | Intervalo |
|---|---|
| Leitura do RTC e atualização do display | a cada 250 ms |
| Leitura do DHT22 | a cada 3 s (o DHT22 exige no mínimo 2 s entre leituras) |
| Backlight aceso após um clique | 5 s |
| Segurar o botão A para entrar ou cancelar o ajuste | 1,5 s |
| Segurar o botão B para abrir o menu | 1,5 s |
| Duração do toque do alarme / do timer | até 60 s / até 30 s (qualquer botão desliga) |
| Linha 2 volta para a data | 30 s sem apertar botões |
| Repetição do botão B no ajuste | começa após 0,5 s e repete a cada 150 ms |
| Tempo sem toque até sair do ajuste | 30 s |
| Debounce dos botões | 30 ms |

---

## 🧰 Materiais

| Qtde | Item | Observação |
|---|---|---|
| 1 | **Placa MH-ET LIVE Tiny88** | ATtiny88 a 16 MHz, 8 KB de flash (cerca de 6 KB livres após o bootloader) e 512 bytes de RAM, com USB |
| 1 | **Módulo Tiny RTC I2C** | Normalmente com **DS1307** e EEPROM 24C32. Confira o chip na placa |
| 1 | **LCD 0802A** (8x2) | Controlador compatível com HD44780, 16 pinos |
| 1 | **Sensor DHT22** | Se for o sensor solto (4 pinos), use um resistor de 10 kΩ |
| 2 | **Botões de pressão** (push button) | Usam o pull-up interno, sem resistor |
| 1 | **Trimpot de 10 kΩ** | Contraste do LCD |
| 2 | **Resistores de 100 Ω** | Um na base e outro no emissor do transistor do backlight |
| 1 | **Resistor de 10 kΩ** | Pull-up do DHT22 (só no sensor solto) |
| 1 | **Capacitor de 100 nF** | Desacoplamento, perto do ATtiny88 |
| 1 | **Bateria LIR2032** | Para o Tiny RTC (veja [Cuidados](#-cuidados)) |
| - | Protoboard, fios e fonte de **5 V** | USB ou carregador |
| 1 | **Transistor NPN BC548** (ou BC547 / 2N2222) | Aciona o backlight (veja [Backlight](#backlight)) |
| 1 | *(para o alarme e o timer)* **Buzzer ativo de 5 V** | Veja [Buzzer](#buzzer) |
| 1 | *(para o buzzer)* **Transistor NPN** (BC548 ou similar) e resistor de **1 kΩ** | Aciona o buzzer sem sobrecarregar o pino |
| 1 | Cabo **micro-USB** | Alimenta e grava a placa. O gravador ISP só é necessário para regravar o bootloader |

---

## 🔌 Esquema de ligação

Tudo é alimentado com **5 V** (pelo USB da placa) e os **GND de todos os módulos são ligados juntos**. Os números abaixo são os da **serigrafia da placa MH-ET LIVE Tiny88** e batem com o `pins_arduino.h` do pacote `mhetlive`.

### Pinos que o projeto evita

| Pino da placa | Motivo |
|---|---|
| **0** | LED de status da placa (`LED_BUILTIN`) |
| **1 e 2** | Ligados ao **USB** da placa (D+ e D-). Ligar o LCD neles pode atrapalhar a gravação |
| **11, 12 e 13** | SPI do conector **ISP** (MOSI, MISO e SCK), deixados livres para regravar o bootloader, se precisar |
| **25** | Fica perto do USB e pode ter função no bootloader |
| **RST** | Reset |

### Resumo dos pinos

| Função | Pino da placa | Porta do ATtiny88 |
|---|---|---|
| LCD RS | 3 | PD3 |
| LCD E | 4 | PD4 |
| LCD D4 | 5 | PD5 |
| LCD D5 | 6 | PD6 |
| LCD D6 | 7 | PD7 |
| LCD D7 | 8 | PB0 |
| Backlight | 9 | PB1 (PWM por hardware) |
| DHT22 (dados) | 10 | PB2 |
| Botão A | 14 | PB7 |
| Botão B | 15 | PA2 |
| Buzzer (via transistor) | 16 | PA3 |
| RTC SDA | A4 (pino 23) | PC4 |
| RTC SCL | A5 (pino 24) | PC5 |

### LCD 0802A (modo 4 bits)

| Pino do LCD | Nome | Liga em (pino da placa) |
|---|---|---|
| 1 | VSS | GND |
| 2 | VDD | 5V |
| 3 | V0 (contraste) | Centro do trimpot de 10 kΩ (extremos em 5V e GND) |
| 4 | RS | 3 |
| 5 | RW | GND |
| 6 | E | 4 |
| 7 a 10 | D0 a D3 | Não ligar |
| 11 | D4 | 5 |
| 12 | D5 | 6 |
| 13 | D6 | 7 |
| 14 | D7 | 8 |
| 15 | A (backlight +) | Emissor do transistor, por resistor de 100 Ω (veja Backlight) |
| 16 | K (backlight −) | GND |

> Em alguns módulos a ordem dos pinos 15 e 16 é diferente. Confira as marcações na placa.

### Módulo Tiny RTC I2C

| Pino do módulo | Liga em |
|---|---|
| VCC | 5V |
| GND | GND |
| SDA | A4 (pino 23) |
| SCL | A5 (pino 24) |

Os demais pinos (SQ, DS, BAT) ficam sem ligar. O endereço I2C do RTC é **0x68** e o da EEPROM é **0x50**.

### Sensor DHT22

| Pino do DHT22 | Liga em |
|---|---|
| VCC (pino 1) | 5V |
| DATA (pino 2) | 10, com resistor de **10 kΩ** entre DATA e VCC |
| NC (pino 3) | Não ligar |
| GND (pino 4) | GND |

> Se o seu DHT22 for um módulo de 3 pinos (VCC, DATA, GND), o resistor já está na placa.

### Botões

| Botão | Liga em |
|---|---|
| A | 14 e GND |
| B | 15 e GND |

Os botões usam `INPUT_PULLUP`, então um lado vai ao pino e o outro ao GND. Não precisa de resistor.

### Backlight

O brilho é controlado por PWM no **pino 9**, por meio de um transistor NPN em **seguidor de emissor**. Esta ligação foi testada no módulo 0802A deste projeto (cerca de 20 mA no LED, e o pino do ATtiny88 fornece só cerca de 1 mA):

```
5V ───────────────────────── Coletor (BC548)
Pino 9 ──[100 Ω]──────────── Base
                              Emissor ──[100 Ω]── LCD pino 15 (A)
                                                  LCD pino 16 (K) ── GND
```

- **Nível alto no pino 9 = mais brilho.** Com 255 (nível 10 no programa) o brilho é máximo, e com 0 o backlight apaga. Não é preciso inverter nada no código.
- Qualquer transistor NPN pequeno serve (BC548, BC547, 2N2222).
- **Remova o jumper de solda do módulo** (veja a observação abaixo). Sem isso, o backlight nunca apaga por completo.

> **Observação importante sobre o módulo:** o 0802A usado aqui tem, na própria placa, um **resistor de 100 Ω ligado ao 5V e, antes dele, um jumper de solda** que deixa o backlight sempre aceso. Enquanto o jumper está soldado, qualquer ligação ao pino A (com resistor em série, com transistor no catodo ou direto) briga com esse caminho: o backlight fica fraquinho mesmo com o pino em nível baixo, ou não apaga. Para checar, com tudo desligado, meça a resistência entre o pino 15 (A) e o pino 2 (VDD) do LCD: um valor baixo (cerca de 100 Ω) indica esse caminho. Procure o jumper de solda perto do resistor, na placa, e remova-o com sugador de solda ou malha dessoldadora. **Depois de remover, o backlight fica apagado até o ATtiny88 acioná-lo.**

Se o seu módulo **não** tiver esse jumper, o mesmo circuito funciona. Em vez do transistor, também dá para ligar o pino 9 direto no pino A, mas só se a corrente medida no brilho máximo ficar abaixo de uns 15 mA (limite recomendado do pino do ATtiny88: 20 mA).

### Buzzer

O alarme e o timer tocam em um **buzzer ativo de 5 V** (aquele que apita sozinho ao receber 5 V, sem precisar de sinal de frequência), ligado ao **pino 16** por um transistor, como o do backlight. A maioria dos buzzers puxa de 10 a 30 mA, perto do limite do pino:

```
5V ──────────── Buzzer (+)
                Buzzer (−) ── Coletor (BC548)
                               Emissor ── GND
Pino 16 ──[1 kΩ]── Base
```

- Se o seu buzzer for do tipo **magnético** (com bobina), coloque um diodo (1N4148 ou 1N4007) em paralelo com ele, com o catodo (faixa) no lado do +5V, para proteger o transistor.
- Um **buzzer passivo** não toca assim: ele precisa de um sinal em frequência. Para esse tipo, o código precisaria de uma pequena mudança, e vale pedir.
- **Não tem buzzer?** O alarme e o timer funcionam do mesmo jeito, com a mensagem piscando na tela e o backlight piscando.

### Diagrama geral

```
                        ┌────────────────────┐
   Botão A ── 14 ───────┤                    ├────── 3 ──► LCD RS
   Botão B ── 15 ───────┤                    ├────── 4 ──► LCD E
        (outro lado     │                    ├────── 5 ──► LCD D4
         no GND)        │   MH-ET LIVE       ├────── 6 ──► LCD D5
                        │     Tiny88         ├────── 7 ──► LCD D6
   DHT22 DATA ── 10 ────┤    (ATtiny88)      ├────── 8 ──► LCD D7
   (+10 kΩ ao 5V)       │                    ├────── 9 ──► Backlight (ver seção Backlight)
                        │                    │
   RTC SDA ──── A4 ─────┤                    │
   RTC SCL ──── A5 ─────┤                    │
                        └─────────┬──────────┘
                                  │
                     5V ──────────┴───────── GND (comum a todos)
```

---

## 🛠️ Instalação

1. Instale a **IDE do Arduino**.
2. Instale o pacote de placas da **MH-ET LIVE** (autor `mhetlive`, versão 1.0.0), conforme as instruções do fabricante ou da loja onde comprou a placa.
3. Não é preciso instalar nenhuma biblioteca: o LCD, o I2C do RTC e o DHT22 têm **drivers próprios** dentro do `.ino`. Isso foi necessário para o programa caber na flash do ATtiny88.
4. Abra o arquivo `relogio_attiny88/relogio_attiny88.ino`.
5. Em **Ferramentas > Placa**, escolha a placa **MHETtiny88** (FQBN `mhetlive:avr:MHETtiny88`, 16 MHz).

---

## 📥 Gravando no ATtiny88

A placa tem **USB com bootloader Micronucleus**, então a gravação é feita pelo cabo micro-USB, sem gravador.

1. Compile e clique em **Carregar**.
2. Quando a IDE pedir, **conecte o USB** (ou aperte o botão **RESET** da placa) para entrar no bootloader.
3. Aguarde o fim da gravação. O programa começa a rodar depois de alguns segundos, porque o bootloader espera um tempo antes de iniciar.

Dicas:
- **Mantenha os pinos 1 e 2 desligados** de qualquer circuito, porque são o USB da placa.
- Se a gravação por USB não funcionar, o bootloader pode estar com problema. Nesse caso, dá para regravá-lo pelo conector **ISP** da placa (MOSI no pino 11, MISO no 12, SCK no 13, mais RST, 5V e GND) com um USBasp ou um Arduino como ISP.

---

## 🕹️ Como usar

### Uso normal

| Ação | Resultado |
|---|---|
| Clicar em **A** ou **B** | Leva o backlight ao brilho máximo por 5 s |
| Clicar em **B** | Troca a linha 2: data, temperatura, umidade, alarme e timer, mínimas e máximas (a troca acontece ao soltar o botão) |
| 30 s sem apertar nada | A linha 2 volta para a data (ou para o timer, se ele estiver contando) |
| Segurar **A** por 1,5 s | Entra no ajuste de **hora e data** |
| Segurar **B** por 1,5 s | Abre o **menu** (Brilho, Alarme e Timer) |
| Alarme ou timer tocando | **Qualquer botão** desliga o toque |

### Ajuste de hora e data

O display mostra `AJUSTAR` na linha 1 e o campo atual na linha 2 (por exemplo, `Hora  14`).

| Ação | Resultado |
|---|---|
| Clicar em **B** | Aumenta o valor do campo (segurando, repete) |
| Clicar em **A** | Avança: Hora, Minuto, Dia, Mês, Ano. No **Ano**, salva e sai |
| Segurar **A** por 1,5 s | **Cancela** e sai sem salvar |
| 30 s sem apertar nada | Cancela e sai sem salvar |

Todos os ajustes seguintes (brilho, alarme e timer) usam os mesmos botões: **B muda o valor, A avança de campo e o último campo salva, e segurar A cancela.**

### Menu

Segure **B** por 1,5 s. O display mostra `MENU` na linha 1 e o item na linha 2. **B** troca o item (`Brilho`, `Alarme`, `Timer`) e **A** abre o item escolhido.

### Ajuste de brilho

O display mostra `BRILHO` e os campos `Min` (brilho em repouso) e `Max` (brilho ao apertar um botão). O backlight mostra ao vivo o nível que você está ajustando. O nível vai de 0 a 10 (0 = apagado, 10 = brilho total), e depois do 10 volta ao 0. Se o máximo ficar abaixo do mínimo, ele é ajustado para igualar o mínimo. Uma boa combinação para deixar o relógio legível no escuro é `Min` em 1 ou 2 e `Max` em 6 a 10.

### Ajuste do alarme

O display mostra `ALARME` e os campos:
1. `Alm` (`Sim` ou `Nao`): liga ou desliga o alarme;
2. `Hora`;
3. `Min`.

No último campo, salva na EEPROM e sai. O alarme toca todos os dias na hora marcada, e a tela do alarme (`Alm07:30`) mostra a hora ou `Alm Off`.

### Ajuste do timer

O display mostra `TIMER` e os campos `Min` (0 a 99) e `Seg` (0 a 59), já preenchidos com o último valor usado (5:00 na primeira vez). No último campo, o timer **começa a contar na hora**, e a linha 2 mostra `Tm 05:00` diminuindo. Para **cancelar** um timer em andamento, abra o menu, escolha `Timer` e confirme `00:00`.

### Mínima e máxima do dia

Aperte **B** até as telas `Tmin`, `Tmax`, `Umin` e `Umax`. Os valores começam a ser registrados com a primeira leitura boa do DHT22 e são zerados quando a data muda.

### Primeiro uso

1. Ligue o relógio. Se o RTC estiver parado (primeira vez ou bateria sem carga), o programa o inicia em `00:00:00` de `01/01/26`.
2. Segure o botão **A** e ajuste hora e data.
3. A partir daí, o RTC guarda a hora mesmo com o relógio desligado.

---

## ⚙️ Personalização no código

As constantes e os recursos opcionais ficam no começo do `.ino`. Os tempos usam 16 bits, então **nenhum deles pode passar de 65535 ms** (cerca de 65 s).

| Constante | Padrão | O que muda |
|---|---|---|
| `TEMPO_LUZ` | `5000` | Tempo do backlight no brilho máximo após um clique, em ms |
| `TEMPO_LONGO` | `1500` | Tempo de segurar um botão para entrar no ajuste ou no menu, em ms |
| `TEMPO_INATIVO` | `30000` | Tempo sem toque até cancelar um ajuste, em ms |
| `TEMPO_VOLTA_DATA` | `30000` | Tempo sem toque até a linha 2 voltar para a data, em ms |
| `USAR_ALARME`, `USAR_TIMER` | `1` | Ligam (1) ou desligam (0) o alarme e o timer |
| `USAR_MINMAX` | `1` | Liga (1) ou desliga (0) a mínima e máxima do dia |
| `I2C_US` | `6` | Meio período do I2C por software, em µs (cerca de 80 kHz; o DS1307 aceita até 100 kHz) |
| Intervalo do DHT22 | `3000` | No `loop()`, intervalo entre leituras, em ms (não use menos de 2000) |

**Mudar de pino:** para economizar flash, os pinos são acessados **direto pelos registradores** (`PORTx`, `DDRx`, `PINx`), e não por `digitalWrite`. Por isso, para mudar um pino é preciso editar a porta e o bit nas definições do começo do `.ino` (`LCD_*`, `DHT_*`, `BOTAO_*`, `BUZZER`, `SDA_*` e `SCL_*`), e não só um número. O backlight (pino 9) usa o PWM do Timer1 (saída OC1A), então mudar esse pino exige alterar também a função `luzAplicar`.

Para trocar o DHT22 por um **DHT11** é preciso mudar também o protocolo de leitura (o DHT11 envia inteiros e exige um sinal de início mais longo), então não basta trocar uma constante.

---

## 💾 Memória do ATtiny88

O ATtiny88 tem só **8 KB de flash** e **512 bytes de RAM**. Para caber:

- O **RTClib não é usado**: o RTC é lido e escrito direto pelos registradores.
- Os pinos são acessados **direto pelos registradores**, o que economiza algumas centenas de bytes em relação ao `digitalWrite` e ao `pinMode`.
- A **biblioteca DHT da Adafruit não é usada**: a leitura do DHT22 é uma função de poucas linhas no próprio `.ino`.
- **`Wire` e `LiquidCrystal` também não são usados**: o I2C é feito por software (nos pinos A4 e A5) e o LCD tem um driver próprio de 4 bits.
- Mesmo com a biblioteca DHT removida, o programa ainda passava da flash em cerca de 600 bytes (6640 de 6012 bytes). Foi por isso que o `Wire` e o `LiquidCrystal` também saíram.
- Não há `snprintf` nem `String`. Os números são montados caractere a caractere.
- Temperatura e umidade são guardadas em décimos (números inteiros) e formatadas por uma função própria, sem `float`.

Na versão 1.7, para caber com os três recursos ligados:

- Os tempos são contados em **16 bits** em vez de 32.
- `_delay_ms` e `_delay_us` substituem o `delay` do Arduino.
- O RTC é lido e escrito em laços.
- O DHT22 é decodificado durante a leitura, sem vetores para guardar os pulsos.
- Os textos do menu e do ajuste ficam em blocos únicos, sem tabelas de ponteiros.
- Funções usadas em vários lugares têm uma única cópia (`noinline`).

Uso medido na IDE do Arduino com o pacote `mhetlive`, com tudo ligado:

| Memória | Usada | Total disponível | Livre |
|---|---|---|---|
| Flash | 5416 bytes (90%) | 6012 bytes | 596 bytes |
| RAM (variáveis globais) | 270 bytes | 512 bytes | 242 bytes |

O bootloader ocupa cerca de 2 KB dos 8 KB, por isso o limite é de 6012 bytes. Se novas mudanças passarem desse limite, desligue um recurso opcional (`USAR_MINMAX`, `USAR_ALARME` ou `USAR_TIMER`) colocando `0`.

---

## ⚠️ Cuidados

- **Bateria do Tiny RTC:** esses módulos foram feitos para a **LIR2032** (recarregável) e têm um circuito de carga. Com uma **CR2032 comum** (não recarregável), a bateria pode ser carregada indevidamente e vazar ou estourar. Use LIR2032, ou remova o diodo e o resistor do circuito de carga.
- **Precisão do DS1307:** adianta ou atrasa vários segundos por semana e varia com a temperatura. Para um relógio de mesa serve, mas precisa de ajuste ocasional.
- **Temperatura do DHT22:** o LCD, o backlight e o regulador esquentam um pouco. Se possível, deixe o sensor na ponta de um fio, afastado da placa.
- **Tela sempre ligada:** só o backlight apaga. Os caracteres continuam no LCD. Em local escuro, só dá para ler com o backlight aceso.
- **Alimentação:** use **5 V** estáveis. O DS1307 precisa de 5 V.

---

## 🩺 Solução de problemas

| Sintoma | O que verificar |
|---|---|
| **LCD acende mas não mostra texto** | Gire o trimpot de contraste (V0). É a causa mais comum |
| **LCD mostra quadrados na linha 1** | Contraste alto demais ou pinos de dados (D4 a D7) trocados |
| **Backlight não acende** | Pino 15 e pino 16 invertidos, jumper de solda do módulo ainda ligado, transistor invertido ou o nível mínimo e máximo de brilho em 0 (ajuste pelo menu) |
| **Aparece `Sem RTC` ou a hora não anda** | Ligação de SDA e SCL, alimentação de 5 V e bateria do RTC. Teste um *I2C scanner*: o RTC deve aparecer em `0x68` |
| **O RTC não responde (`Sem RTC`)** | O I2C é feito por software em A4 (SDA) e A5 (SCL). Confira os fios, os 5V e o endereço 0x68. O módulo precisa ter os resistores de pull-up (a maioria dos Tiny RTC tem) |
| **Hora volta para 00:00 sempre** | Bateria do RTC descarregada ou mal encaixada |
| **`T:--` ou `U:--` o tempo todo** | Pino de dados do DHT22, resistor de 10 kΩ e alimentação |
| **O backlight fica levemente aceso no nível 0 (ou nunca apaga)** | Provavelmente o jumper de solda do módulo ainda está ligando o 5V ao pino A por um resistor. Meça a resistência entre os pinos 15 e 2 do LCD (com tudo desligado) e remova o jumper, como descrito na seção [Backlight](#backlight) |
| **O alarme ou o timer não faz barulho** | Confira o buzzer (ativo, de 5 V), o transistor, o resistor de 1 kΩ na base e o pino 16. Mesmo sem som, a tela deve mostrar `ALARME!` ou `TIMER!` piscando e o backlight deve piscar |
| **O alarme não toca na hora** | Confira se a tela do alarme mostra a hora e não `Alm Off`, e se a hora do RTC está certa (os segundos do alarme são os do minuto marcado) |
| **A mínima e a máxima mostram `--`** | Ainda não houve uma leitura boa do DHT22 desde que o relógio ligou ou desde que a data mudou |
| **Temperatura mais alta que o ambiente** | O sensor está perto de componentes quentes. Afaste-o |
| **`region 'text' overflowed`** (a compilação passa de 100% da flash) | Veja a seção [Memória do ATtiny88](#-memória-do-attiny88) |
| **Os botões não respondem** | Um lado no pino (14 para o A e 15 para o B) e o outro no GND |
| **Os pinos não batem com o código** | Use a numeração da serigrafia da placa MH-ET LIVE Tiny88 e confira as constantes no começo do `.ino` |
| **O programa demora a iniciar depois de ligar** | É o bootloader aguardando alguns segundos antes de rodar o programa. Isso é normal |
| **A gravação por USB não funciona** | Desconecte tudo dos pinos 1 e 2, tente outro cabo USB (com dados) e aperte RESET quando a IDE pedir. Se ainda assim falhar, regrave o bootloader pelo conector ISP |

---

## 📁 Estrutura do repositório

```
relogio-attiny88/
├── relogio_attiny88/
│   └── relogio_attiny88.ino      # programa do relógio
├── docs/
│   └── img/                      # fotos e esquemas da montagem
└── README.md
```

---

## 📜 Histórico de versões

| Versão | Principais mudanças |
|---|---|
| **1.7** | Otimização de flash (tempos em 16 bits, `_delay_ms`, RTC em laços, DHT22 sem vetores, textos compactados). Mínima e máxima, alarme e timer ligados juntos, testados no hardware |
| **1.6.3** | Alarme e timer ligados por padrão e a mínima e máxima do dia opcional (`USAR_MINMAX 0`), deixando folga na flash |
| **1.6.2** | PWM do backlight direto no Timer1 (sem `analogWrite`), EEPROM em bloco, telas de mínima e máxima por tabela e divisão por 10 sem rotina de divisão. O timer passa a vir desligado por falta de flash |
| **1.6.1** | Para caber nos 6012 bytes de flash livres: acesso direto aos pinos pelos registradores (LCD, I2C, DHT22, botões e buzzer), tabelas no lugar de contas, timer sem divisões e I2C a cerca de 80 kHz |
| **1.6** | Mínima e máxima do dia, alarme (com buzzer, EEPROM), timer (contagem regressiva), menu no botão B e telas reorganizadas. O modo de depuração do DHT22 (`DEBUG_DHT`) foi removido, já que a leitura está validada. Recursos opcionais desligáveis por `USAR_*` |
| **1.5.1** | Hardware do backlight testado e documentado: BC548 em seguidor de emissor, depois de remover o jumper de solda do módulo LCD. O nível 0 apaga de verdade (o PWM é desconectado do pino) |
| **1.5** | A linha 2 volta para a data após 30 s sem apertar botões. Brilho do backlight por PWM, com mínimo e máximo ajustáveis no próprio relógio (segurando B) e guardados na EEPROM |
| **1.4** | As contagens dos pulsos do DHT22 passam a ser guardadas e decodificadas fora da parte crítica (como na biblioteca da Adafruit). Telas extras de diagnóstico com `DEBUG_DHT` |
| **1.3** | Leitura do DHT22 mais robusta (espera a resposta do sensor em vez de um atraso fixo) e descarte de valores fora da faixa do sensor. Modo `DEBUG_DHT` para ver os bytes brutos |
| **1.2** | Sem bibliotecas externas: drivers próprios para o LCD, o I2C do RTC e o DHT22, para caber nos 6012 bytes de flash livres da placa. Aviso `Sem RTC` no display |
| **1.1** | Leitura do DHT22 por função própria, sem a biblioteca da Adafruit e sem `float` (libera cerca de 2 a 3 KB de flash), e pinos remapeados para a placa MH-ET LIVE Tiny88 |
| **1.0** | Hora e data pelo Tiny RTC, temperatura e umidade pelo DHT22, LCD 0802A, backlight apagado que acende ao clicar, dois botões, ajuste de hora e data segurando o botão A, e código enxuto para caber no ATtiny88 |

---

## 🔮 Ideias futuras

- **Temperatura do RTC e precisão:** trocar o Tiny RTC (DS1307) por um **DS3231**, bem mais preciso e com sensor de temperatura próprio.
- **Sensor de luz (LDR)** para o brilho do backlight se ajustar sozinho ao ambiente.
- **Alerta** de umidade alta ou baixa com LED ou buzzer.
- **Escolha de formato** da hora (12 h ou 24 h) e da data.
- Versão com **ESP32**, enviando as leituras para um painel web.

---

## 🙏 Créditos e licença

- Placa: **MH-ET LIVE Tiny88** (ATtiny88 a 16 MHz, bootloader Micronucleus) e o pacote de placas `mhetlive`.
- Sem bibliotecas externas. O driver do LCD segue o protocolo do HD44780, o I2C é por software, e a leitura do DHT22 segue o protocolo do sensor, com a ideia de comparar a duração dos pulsos usada na biblioteca da Adafruit.
- Display: LCD 0802A, compatível com o controlador HD44780.

Este projeto é distribuído sob a **licença MIT**. Inclua um arquivo `LICENSE` na raiz do repositório.

```
MIT License

Copyright (c) 2026 Luismar Pavani

É concedida permissão, gratuitamente, a qualquer pessoa que obtenha uma cópia deste
software e dos arquivos de documentação associados, para lidar com o Software sem
restrições, incluindo, sem limitação, os direitos de usar, copiar, modificar, mesclar,
publicar, distribuir, sublicenciar e/ou vender cópias do Software, sujeito às condições
do texto completo da licença MIT (https://opensource.org/licenses/MIT).
```
