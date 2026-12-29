/*
  Mini Relógio ATtiny88
  ---------------------
  Hora, data, temperatura e umidade em um LCD 0802A (8x2), com mínima e máxima do dia,
  alarme e timer (contagem regressiva).
  - RTC: módulo Tiny RTC I2C (DS1307), lido pelos registradores
  - Sensor: DHT22
  - Backlight por PWM (BC548 em seguidor de emissor): brilho mínimo em repouso e máximo ao apertar um botão

  Botões:
  - A (clique): acende a luz.   A (segurar): ajuste de hora e data.
  - B (clique): troca a linha 2 (data, temperatura, umidade, alarme, mínimas e máximas, timer).
  - B (segurar): menu com Brilho, Alarme e Timer.
  - Em qualquer ajuste: B aumenta o valor, A avança para o próximo campo (o último salva),
    segurar A cancela. Com o alarme ou o timer tocando, qualquer botão desliga o toque.
  - A linha 2 volta sozinha para a data (ou para o timer, se ele estiver rodando) depois de 30 s.

  Placa: MH-ET LIVE Tiny88 / MH-Tiny (ATtiny88, 16 MHz, USB com bootloader Micronucleus)
  Pacote no Arduino IDE: "MH-ET LIVE" (FQBN mhetlive:avr:MHETtiny88)

  Ligações (numeração da serigrafia da placa -> porta do ATtiny88):
    LCD RS=3 (PD3), E=4 (PD4), D4=5 (PD5), D5=6 (PD6), D6=7 (PD7), D7=8 (PB0)
    Backlight: 9 (PB1, PWM) -> 100 ohms -> base do BC548
    DHT22: 10 (PB2)
    Botão A: 14 (PB7)    Botão B: 15 (PA2)
    Buzzer: 16 (PA3), por transistor
    RTC: SDA = A4 (PC4), SCL = A5 (PC5)
  Evitados de propósito: 0 (LED da placa), 1 e 2 (USB do bootloader), 11 a 13 (ISP) e RST.

  Para caber nos 6012 bytes de flash livres depois do bootloader, os pinos são acessados
  direto pelos registradores (PORTx, DDRx, PINx) em vez de digitalWrite/digitalRead. Por isso,
  se você mudar um pino, precisa mudar também a porta e o bit nas definições abaixo.
  Se a compilação passar do limite, desligue um recurso opcional nas linhas USAR_*.

  Versão 1.7: otimização de flash (tempos em 16 bits, _delay_ms, RTC em laços, DHT22 sem vetores,
  textos compactados), com os três recursos ligados.
  Versão 1.6.3: alarme e timer ligados por padrão e a mínima e máxima do dia opcional
  (USAR_MINMAX 0), para a flash não ficar no limite.
  Versão 1.6.2: PWM do backlight direto no Timer1 (sem analogWrite), EEPROM em bloco,
  telas de mínima e máxima por tabela, I2C com atraso compartilhado e divisão por 10 sem rotina
  de divisão.
  Versão 1.6.1: acesso direto aos pinos, tabelas no lugar de contas e timer sem divisões,
  para economizar flash.
  Versão 1.6: mínima e máxima do dia, alarme (com EEPROM), timer, menu no botão B.
  Versão 1.5.1: hardware do backlight com BC548 em seguidor de emissor; nível 0 apaga de verdade.
  Versão 1.5: volta sozinha para a data; brilho mínimo/máximo ajustável (PWM, EEPROM).
  Versão 1.4: contagens dos pulsos do DHT22 decodificadas fora da parte crítica.
  Versão 1.2: sem bibliotecas externas (LCD, I2C e DHT22 com drivers próprios, sem float).
*/

#include <avr/eeprom.h>
#include <util/delay.h>

// ---------- Recursos opcionais (ponha 0 para economizar flash) ----------
#define USAR_MINMAX 1   // mínima e máxima do dia
#define USAR_ALARME 1   // alarme (precisa de buzzer no pino 16, ou usa só a tela e a luz)
#define USAR_TIMER  1   // timer (contagem regressiva)
#define USAR_TOQUE (USAR_ALARME || USAR_TIMER)

// ---------- Pinos, direto pelos registradores ----------
// LCD: RS = PD3, E = PD4, D4 = PD5, D5 = PD6, D6 = PD7, D7 = PB0
#define LCD_RS(v)  do { if (v) PORTD |= _BV(3); else PORTD &= ~_BV(3); } while (0)
#define LCD_E_ALTO()  (PORTD |= _BV(4))
#define LCD_E_BAIXO() (PORTD &= ~_BV(4))
// Backlight: pino 9 = PB1 (PWM por hardware)
const uint8_t PIN_LUZ = 9;
// DHT22: pino 10 = PB2
#define DHT_DDR  DDRB
#define DHT_PORT PORTB
#define DHT_PIN  PINB
#define DHT_BIT  2
// Botões: A = pino 14 = PB7, B = pino 15 = PA2 (pull-up interno, outro lado no GND)
#define BOTAO_A_APERTADO() (!(PINB & _BV(7)))
#define BOTAO_B_APERTADO() (!(PINA & _BV(2)))
// Buzzer: pino 16 = PA3 (alto = toca)
#define BUZZER(v)  do { if (v) PORTA |= _BV(3); else PORTA &= ~_BV(3); } while (0)
// RTC por I2C de software: SDA = PC4, SCL = PC5 (open-drain: DDR=1 puxa para baixo, DDR=0 solta)
#define SDA_BAIXO() (DDRC |= _BV(4))
#define SDA_SOLTA() (DDRC &= ~_BV(4))
#define SCL_BAIXO() (DDRC |= _BV(5))
#define SCL_SOLTA() (DDRC &= ~_BV(5))
#define SDA_LER()   (PINC & _BV(4))

// ---------- Tempos ----------
const uint16_t TEMPO_LUZ     = 5000;   // luz no brilho máximo após o clique (ms)
const uint16_t TEMPO_LONGO   = 1500;   // segurar um botão (ms)
const uint16_t TEMPO_INATIVO = 30000;  // sai do ajuste sozinho (ms)
const uint16_t TEMPO_VOLTA_DATA = 30000;  // volta para a data sem apertar botões (ms)
const uint8_t I2C_US = 6;                   // meio período do I2C (µs), cerca de 80 kHz

// ---------- Telas da linha 2 (a ordem segue os recursos ligados) ----------
enum {
  T_DATA, T_TEMP, T_UMID,
#if USAR_ALARME
  T_ALARME,
#endif
#if USAR_MINMAX
  T_TMIN, T_TMAX, T_UMIN, T_UMAX,
#endif
#if USAR_TIMER
  T_TIMER,
#endif
  T_FIM
};

// ---------- Estado ----------
uint8_t hora, minu, seg, dia, mes, ano;
bool rtcParado = false;
bool rtcOk = false;

int temp10 = 0, umid10 = 0;   // décimos de grau e de %
bool dhtOk = false;
uint16_t ultDHT = 0, ultDesenho = 0;

uint8_t tela = T_DATA;
// modo: 0 normal | 1..5 hora e data | 6..7 brilho | 8 menu | 9..11 alarme | 12..13 timer
uint8_t modo = 0;
uint8_t aj[12];   // valores em ajuste: hora, min, dia, mes, ano, luz mín, luz máx, alarme ligado,
                  // alarme hora, alarme min, timer min, timer seg
uint16_t ultAcao = 0;

uint8_t menuIds[3], menuQtd = 1, menuIdx = 0;   // 0 brilho, 1 alarme, 2 timer

bool luzLigada = false;
uint16_t luzInicio = 0;
uint8_t luzMin = 0, luzMax = 10;   // níveis de brilho de 0 a 10 (0 = apagado)
uint8_t luzNivelAtual = 255;       // último nível aplicado (255 = nenhum ainda)

#if USAR_MINMAX
int tMin = 0, tMax = 0, uMin = 0, uMax = 0;   // mínima e máxima do dia (décimos)
uint8_t mmDia = 255;                          // dia em que foram registradas (255 = nenhuma)
#endif

#if USAR_ALARME
bool alarmeOn = false;
uint8_t alHora = 7, alMin = 0;
bool alarmeDisparado = false;
#endif

#if USAR_TIMER
uint8_t timerEstado = 0;             // 0 parado, 1 contando, 2 terminou (tocando)
uint8_t timerMin = 0, timerSeg = 0;  // tempo restante
uint8_t ultSeg = 255;                // último segundo do RTC visto
uint8_t timerPadraoMin = 1, timerPadraoSeg = 0;
#endif

#if USAR_TOQUE
uint8_t toque = 0;                   // 0 nada, 1 alarme, 2 timer
uint16_t toqueInicio = 0;
#endif

// Botões
bool aEst = false, aAnt = false, bEst = false, bAnt = false;
uint16_t aTm = 0, bTm = 0, aInicio = 0, bInicio = 0, bRep = 0;
bool aLongoFeito = false, bLongoFeito = false;

// ---------- LCD HD44780, 4 bits, RW no GND ----------
// Os bits D4, D5, D6 estão em PD5, PD6, PD7 (consecutivos) e D7 em PB0.
void lcdNibble(uint8_t v) {
  PORTD = (PORTD & 0x1F) | ((v & 0x07) << 5);   // mantém PD0 a PD4 (RS, E e pinos da placa)
  if (v & 0x08) PORTB |= _BV(0); else PORTB &= ~_BV(0);
  LCD_E_ALTO();
  _delay_us(1);
  LCD_E_BAIXO();
  _delay_us(50);
}

__attribute__((noinline)) void lcdEnviar(uint8_t v, bool dado) {
  LCD_RS(dado);
  lcdNibble(v >> 4);
  lcdNibble(v & 0x0F);
}

void lcdIniciar() {
  DDRD |= 0xF8;                 // PD3 a PD7 como saída
  DDRB |= _BV(0);               // PB0 como saída
  PORTD &= 0x07;                // zera RS, E, D4, D5 e D6
  PORTB &= ~_BV(0);
  _delay_ms(50);
  lcdNibble(0x03); _delay_ms(5);
  lcdNibble(0x03); _delay_us(150);
  lcdNibble(0x03); _delay_us(150);
  lcdNibble(0x02);              // passa para o modo de 4 bits
  lcdEnviar(0x28, false);       // 4 bits, 2 linhas, fonte 5x8
  lcdEnviar(0x0C, false);       // display ligado, sem cursor
  lcdEnviar(0x06, false);       // cursor avança para a direita
  lcdEnviar(0x01, false);       // limpa
  _delay_ms(2);
}

// Escreve um texto a partir da primeira coluna da linha 0 ou 1
__attribute__((noinline)) void lcdTexto(uint8_t linha, const char *t) {
  lcdEnviar(0x80 | (linha ? 0x40 : 0x00), false);
  while (*t) lcdEnviar(*t++, true);
}

// ---------- I2C por software (open-drain, pull-ups do módulo RTC) ----------
static void __attribute__((noinline)) i2cAtraso() { _delay_us(I2C_US); }

void i2cIniciar() {
  PORTC &= ~(_BV(4) | _BV(5));  // o nível 0 fica sempre no registrador de saída
  SDA_SOLTA();
  SCL_SOLTA();
}

void i2cInicio() {
  SDA_SOLTA(); SCL_SOLTA(); i2cAtraso();
  SDA_BAIXO(); i2cAtraso();
  SCL_BAIXO();
}

void i2cFim() {
  SDA_BAIXO(); i2cAtraso();
  SCL_SOLTA(); i2cAtraso();
  SDA_SOLTA(); i2cAtraso();
}

// Devolve true se o dispositivo respondeu (ACK)
bool i2cEscrever(uint8_t b) {
  for (uint8_t i = 0; i < 8; i++) {
    if (b & 0x80) SDA_SOLTA(); else SDA_BAIXO();
    b <<= 1;
    i2cAtraso();
    SCL_SOLTA(); i2cAtraso();
    SCL_BAIXO();
  }
  SDA_SOLTA(); i2cAtraso();
  SCL_SOLTA(); i2cAtraso();
  bool ack = !SDA_LER();
  SCL_BAIXO();
  return ack;
}

uint8_t i2cLer(bool ack) {
  uint8_t v = 0;
  SDA_SOLTA();
  for (uint8_t i = 0; i < 8; i++) {
    i2cAtraso();
    SCL_SOLTA(); i2cAtraso();
    v = (v << 1) | (SDA_LER() ? 1 : 0);
    SCL_BAIXO();
  }
  if (ack) SDA_BAIXO(); else SDA_SOLTA();
  i2cAtraso();
  SCL_SOLTA(); i2cAtraso();
  SCL_BAIXO();
  SDA_SOLTA();
  return v;
}

// ---------- RTC (DS1307 pelos registradores, endereço 0x68) ----------
uint8_t bcd2dec(uint8_t v) { return v - 6 * (v >> 4); }
uint8_t dec2bcd(uint8_t v) { return v + 6 * (v / 10); }

__attribute__((noinline)) void rtcLer() {
  i2cInicio();
  rtcOk = i2cEscrever(0xD0);           // endereço 0x68 + escrita
  if (!rtcOk) { i2cFim(); return; }
  i2cEscrever(0x00);                   // começa no registrador 0
  i2cInicio();
  i2cEscrever(0xD1);                   // endereço 0x68 + leitura
  uint8_t r[7];                        // seg, min, hora, dia da semana, dia, mês, ano
  for (uint8_t i = 0; i < 7; i++) {
    uint8_t v = i2cLer(i < 6);
    if (i == 0) { rtcParado = v & 0x80; v &= 0x7F; }
    r[i] = bcd2dec(v);                 // o relógio é sempre gravado em 24 h
  }
  i2cFim();
  seg = r[0]; minu = r[1]; hora = r[2]; dia = r[4]; mes = r[5]; ano = r[6];
}

void rtcEscrever(uint8_t h, uint8_t m, uint8_t d, uint8_t mo, uint8_t a) {
  // registradores: início em 0, seg = 0 (CH = 0), min, hora, dia da semana, dia, mês, ano
  uint8_t r[8] = {0, 0, m, h, 1, d, mo, a};
  i2cInicio();
  i2cEscrever(0xD0);
  for (uint8_t i = 0; i < 8; i++) i2cEscrever(dec2bcd(r[i]));
  i2cFim();
}

// ---------- DHT22 (leitura própria, sem float) ----------
#define DHT_TIMEOUT 0xFFFF

// Conta quantas voltas o pino fica no nível dado (mede a duração relativa do pulso)
uint16_t dhtContar(bool nivel) {
  uint16_t n = 0;
  while (((DHT_PIN & _BV(DHT_BIT)) != 0) == nivel) {
    if (++n >= 3000) return DHT_TIMEOUT;
  }
  return n;
}

// Lê o DHT22. Devolve true se a leitura, o checksum e a faixa dos valores estiverem corretos.
bool lerDHT(int &t10, int &u10) {
  uint8_t d[5] = {0, 0, 0, 0, 0};
  bool ok = true;
  uint8_t bits = 0;

  DHT_DDR |= _BV(DHT_BIT);        // saída em nível baixo: sinal de início
  DHT_PORT &= ~_BV(DHT_BIT);
  _delay_ms(2);                       // mínimo 1 ms

  noInterrupts();
  DHT_PORT |= _BV(DHT_BIT);       // sobe a linha por um instante...
  DHT_DDR &= ~_BV(DHT_BIT);       // ...e solta (entrada com pull-up)
  _delay_us(10);
  // Espera o sensor responder, sem supor em que instante isso acontece:
  // alto (até o sensor puxar), baixo (~80 us), alto (~80 us)
  if (dhtContar(true) == DHT_TIMEOUT) ok = false;
  if (ok && (dhtContar(false) == DHT_TIMEOUT || dhtContar(true) == DHT_TIMEOUT)) ok = false;
  for (uint8_t i = 0; ok && i < 40; i++) {
    uint16_t baixo = dhtContar(false);   // ~50 us
    uint16_t alto  = dhtContar(true);    // ~26 us = bit 0, ~70 us = bit 1
    if (baixo == DHT_TIMEOUT || alto == DHT_TIMEOUT) { ok = false; break; }
    bits <<= 1;
    if (alto > baixo) bits |= 1;           // pulso alto longo = bit 1
    if ((i & 7) == 7) d[i >> 3] = bits;
  }
  interrupts();

  if (!ok) return false;
  if (((d[0] + d[1] + d[2] + d[3]) & 0xFF) != d[4]) return false;
  int u = ((int)d[0] << 8) | d[1];
  int t = ((int)(d[2] & 0x7F) << 8) | d[3];
  if (d[2] & 0x80) t = -t;
  if (u > 1000 || t < -400 || t > 800) return false;   // fora da faixa do sensor: descarta
  u10 = u;
  t10 = t;
  return true;
}

// ---------- Luz ----------
// PWM do backlight direto no Timer1 (pino 9 = OC1A), sem analogWrite, para economizar flash.
#if defined(TCCR1A) && defined(TCCR1B) && defined(OCR1A) && defined(COM1A1) && defined(COM1A0) && defined(WGM10) && defined(CS11) && defined(CS10)
#define PWM_DIRETO 1
#else
#define PWM_DIRETO 0
#endif
// Valor do PWM para cada nível de brilho de 0 a 10 (curva quadrática, parecida com a do olho)
static const uint8_t PWM_NIVEL[11] PROGMEM = {0, 2, 10, 22, 40, 63, 91, 124, 163, 206, 255};

__attribute__((noinline)) void luzAplicar(uint8_t nivel) {
  if (nivel == luzNivelAtual) return;
  luzNivelAtual = nivel;
  uint8_t pwm = pgm_read_byte(&PWM_NIVEL[nivel]);
  if (pwm == 0) {
    // Nível 0 = apagado de verdade. Com o PWM ligado e OCR = 0, ainda sobra um pulso mínimo
    // a cada ciclo. Por isso o PWM é desconectado do pino (OC1A, que é o pino 9) antes de
    // forçar o nível baixo.
#if defined(TCCR1A) && defined(COM1A1) && defined(COM1A0)
    TCCR1A &= ~(_BV(COM1A1) | _BV(COM1A0));
#endif
    PORTB &= ~_BV(1);
  } else {
#if PWM_DIRETO
    TCCR1A |= _BV(COM1A1);      // liga o PWM no pino
    OCR1A = pwm;
#else
    analogWrite(PIN_LUZ, pwm);
#endif
  }
}

void acenderLuz() {
  luzLigada = true;
  luzInicio = millis();
  luzAplicar(luzMax);
}

// ---------- EEPROM ----------
// byte 0 = marca (0xA5), 1 = brilho mínimo, 2 = brilho máximo, 3 = alarme ligado,
// 4 = hora do alarme, 5 = minuto do alarme
__attribute__((noinline)) void eepromSalvar() {
  uint8_t c[6] = {0xA5, luzMin, luzMax, 0, 0, 0};
#if USAR_ALARME
  c[3] = alarmeOn; c[4] = alHora; c[5] = alMin;
#endif
  eeprom_update_block(c, (void *)0, 6);
}

void eepromCarregar() {
  uint8_t c[6];
  eeprom_read_block(c, (void *)0, 6);
  if (c[0] != 0xA5) return;
  if (c[1] <= 10 && c[2] <= 10 && c[2] >= c[1]) { luzMin = c[1]; luzMax = c[2]; }
#if USAR_ALARME
  if (c[3] <= 1 && c[4] <= 23 && c[5] <= 59) { alarmeOn = c[3]; alHora = c[4]; alMin = c[5]; }
#endif
}

// ---------- Formatação sem snprintf ----------
__attribute__((noinline)) void fmt2(char *p, uint8_t v) { p[0] = '0' + v / 10; p[1] = '0' + v % 10; }

// escreve valor*10 como "-12.3"; devolve quantos caracteres usou (no máximo 6)
__attribute__((noinline)) uint8_t fmtDec(char *p, int v10) {
  uint8_t n = 0;
  if (v10 < 0) { p[n++] = '-'; v10 = -v10; }
  uint8_t inteiro = 0;
  while (v10 >= 10) { v10 -= 10; inteiro++; }   // divisão por 10 sem a rotina de divisão de 16 bits
  if (inteiro >= 100) p[n++] = '0' + inteiro / 100;
  if (inteiro >= 10)  p[n++] = '0' + (inteiro / 10) % 10;
  p[n++] = '0' + inteiro % 10;
  p[n++] = '.';
  p[n++] = '0' + v10;
  return n;
}

// Copia um texto para dentro de uma linha, sem passar de 'max' caracteres
void copiar(char *d, const char *t, uint8_t max) {
  for (uint8_t i = 0; t[i] && i < max; i++) d[i] = t[i];
}

__attribute__((noinline)) uint8_t diasNoMes(uint8_t m, uint8_t a) {
  if (m == 2) return (a % 4 == 0) ? 29 : 28;  // vale para 2000 a 2099
  if (m == 4 || m == 6 || m == 9 || m == 11) return 30;
  return 31;
}

// ---------- Toque (alarme e timer) ----------
#if USAR_TOQUE
void iniciarToque(uint8_t tipo) {
  toque = tipo;
  toqueInicio = millis();
}

void pararToque() {
  toque = 0;
  BUZZER(0);
  luzLigada = false;
  luzNivelAtual = 255;          // força reaplicar o brilho de repouso
  luzAplicar(luzMin);
#if USAR_TIMER
  if (timerEstado == 2) timerEstado = 0;
#endif
}
#endif

// ---------- Mínima e máxima do dia ----------
#if USAR_MINMAX
// Chamado depois de cada leitura boa do DHT22. Zera tudo quando o dia muda.
void mmAtualizar() {
  if (!rtcOk) return;
  if (mmDia != dia) {
    mmDia = dia;
    tMin = tMax = temp10;
    uMin = uMax = umid10;
    return;
  }
  if (temp10 < tMin) tMin = temp10;
  if (temp10 > tMax) tMax = temp10;
  if (umid10 < uMin) uMin = umid10;
  if (umid10 > uMax) uMax = umid10;
}

// Linha de uma das quatro telas de mínima e máxima (i = 0 Tmin, 1 Tmax, 2 Umin, 3 Umax)
void telaMM(char *l, uint8_t i) {
  static const char ROT[] = "TminTmaxUminUmax";
  copiar(l, ROT + i * 4, 4);
  if (mmDia == 255) { l[4] = '-'; l[5] = '-'; return; }
  int v = (i == 0) ? tMin : (i == 1) ? tMax : (i == 2) ? uMin : uMax;
  char t[7];
  uint8_t n = fmtDec(t, v);
  for (uint8_t k = 0; k < n && 4 + k < 8; k++) l[4 + k] = t[k];
}
#endif

// ---------- Eventos que dependem da hora (alarme, timer) ----------
void verificarEventos() {
  if (!rtcOk) return;
#if USAR_ALARME
  bool igual = alarmeOn && hora == alHora && minu == alMin;
  if (igual && !alarmeDisparado) { alarmeDisparado = true; iniciarToque(1); }
  if (!igual) alarmeDisparado = false;
#endif
#if USAR_TIMER
  if (seg != ultSeg) {                       // um segundo do RTC se passou
    ultSeg = seg;
    if (timerEstado == 1) {
      if (timerSeg > 0) timerSeg--;
      else if (timerMin > 0) { timerMin--; timerSeg = 59; }
      if (timerMin == 0 && timerSeg == 0) { timerEstado = 2; iniciarToque(2); }
    }
  }
#endif
}

// ---------- Ajuste e menu ----------
uint8_t campo() { return modo < 8 ? modo - 1 : modo - 2; }   // modos 1..7 -> 0..6, 9..13 -> 7..11

void entrarAjuste() {          // hora e data (segurar A)
  rtcLer();
  if (!rtcOk) return;
  aj[0] = hora; aj[1] = minu; aj[2] = dia; aj[3] = mes; aj[4] = ano;
  modo = 1;
  ultAcao = millis();
}

void entrarAjusteLuz() {       // brilho do backlight
  aj[5] = luzMin; aj[6] = luzMax;
  modo = 6;
  ultAcao = millis();
}

#if USAR_ALARME
void entrarAjusteAlarme() {
  aj[7] = alarmeOn; aj[8] = alHora; aj[9] = alMin;
  modo = 9;
  ultAcao = millis();
}
#endif

#if USAR_TIMER
void entrarAjusteTimer() {
  aj[10] = timerPadraoMin; aj[11] = timerPadraoSeg;
  modo = 12;
  ultAcao = millis();
}
#endif

void entrarMenu() {            // segurar B
  menuIdx = 0;
  ultAcao = millis();
  if (menuQtd == 1) entrarAjusteLuz();
  else modo = 8;
}

void sairAjuste(bool salvar) {
  if (salvar) {
    if (modo <= 5) {
      if (aj[2] > diasNoMes(aj[3], aj[4])) aj[2] = diasNoMes(aj[3], aj[4]);
      rtcEscrever(aj[0], aj[1], aj[2], aj[3], aj[4]);
    } else if (modo <= 7) {
      luzMin = aj[5];
      luzMax = aj[6] < aj[5] ? aj[5] : aj[6];   // o máximo nunca fica abaixo do mínimo
      eepromSalvar();
    }
#if USAR_ALARME
    else if (modo >= 9 && modo <= 11) {
      alarmeOn = aj[7]; alHora = aj[8]; alMin = aj[9];
      alarmeDisparado = false;
      eepromSalvar();
    }
#endif
#if USAR_TIMER
    else if (modo >= 12) {
      timerPadraoMin = aj[10]; timerPadraoSeg = aj[11];
      if (aj[10] || aj[11]) {
        rtcLer();
        ultSeg = seg;               // o primeiro desconto acontece no próximo segundo
        timerMin = aj[10]; timerSeg = aj[11];
        timerEstado = 1;
        tela = T_TIMER;
      } else {
        timerEstado = 0;            // 00:00 cancela o timer
      }
    }
#endif
  }
  modo = 0;
}

void proximoCampo() {
  if (modo == 8) {                          // menu: escolhe o item
    uint8_t id = menuIds[menuIdx];
    if (id == 0) entrarAjusteLuz();
#if USAR_ALARME
    else if (id == 1) entrarAjusteAlarme();
#endif
#if USAR_TIMER
    else entrarAjusteTimer();
#endif
    return;
  }
  if (modo == 5 || modo == 7 || modo == 11 || modo == 13) sairAjuste(true);
  else modo++;
}

// Limites de cada campo de ajuste (o dia usa o tamanho do mês)
static const uint8_t AJ_MIN[12] PROGMEM = {0,  0,  1,  1,  0,  0,  0, 0,  0,  0,  0,  0};
static const uint8_t AJ_MAX[12] PROGMEM = {23, 59, 31, 12, 99, 10, 10, 1, 23, 59, 99, 59};

void incrementar() {
  uint8_t i = campo();
  uint8_t mx = (i == 2) ? diasNoMes(aj[3], aj[4]) : pgm_read_byte(&AJ_MAX[i]);
  if (++aj[i] > mx) aj[i] = pgm_read_byte(&AJ_MIN[i]);
}

// ---------- Botões ----------
bool lerDeb(bool lido, bool &est, uint16_t &t) {
  uint16_t ms = millis();
  if (lido != est && (uint16_t)(ms - t) > 30) { est = lido; t = ms; }
  return est;
}

uint8_t telaInicial() {
#if USAR_TIMER
  if (timerEstado == 1) return T_TIMER;
#endif
  return T_DATA;
}

void acaoB() {
  if (modo == 0) {
    if (++tela >= T_FIM) tela = 0;
#if USAR_TIMER
    if (tela == T_TIMER && timerEstado == 0) tela = T_DATA;   // sem timer rodando, pula a tela
#endif
  } else if (modo == 8) {
    if (++menuIdx >= menuQtd) menuIdx = 0;
  } else {
    incrementar();
  }
}

// ---------- Tela ----------
void desenhar() {
  char l[9];
  uint8_t n;

  if (modo == 0) {
    if (!rtcOk) {
      lcdTexto(0, "Sem RTC ");
      lcdTexto(1, "        ");
      return;
    }
    // Linha 1: hora
    memset(l, ' ', 8); l[8] = 0;
    fmt2(l, hora); l[2] = ':'; fmt2(l + 3, minu); l[5] = ':'; fmt2(l + 6, seg);
    lcdTexto(0, l);

    // Linha 2
    memset(l, ' ', 8); l[8] = 0;
    bool msg = false;
#if USAR_TOQUE
    if (toque) {                              // alarme ou timer tocando: mensagem piscando
      msg = true;
      if ((millis() >> 9) & 1) copiar(l, toque == 1 ? "ALARME!" : "TIMER!", 8);
    }
#endif
    if (!msg) {
      switch (tela) {
        case T_DATA:
          fmt2(l, dia); l[2] = '/'; fmt2(l + 3, mes); l[5] = '/'; fmt2(l + 6, ano);
          break;
        case T_TEMP:
          l[0] = 'T'; l[1] = ':';
          if (!dhtOk) { l[2] = '-'; l[3] = '-'; }
          else { n = fmtDec(l + 2, temp10); l[2 + n] = 'C'; }
          break;
        case T_UMID:
          l[0] = 'U'; l[1] = ':';
          if (!dhtOk) { l[2] = '-'; l[3] = '-'; }
          else { n = fmtDec(l + 2, umid10); l[2 + n] = '%'; }
          break;
#if USAR_ALARME
        case T_ALARME:
          l[0] = 'A'; l[1] = 'l'; l[2] = 'm';
          if (alarmeOn) { fmt2(l + 3, alHora); l[5] = ':'; fmt2(l + 6, alMin); }
          else { l[4] = 'O'; l[5] = 'f'; l[6] = 'f'; }
          break;
#endif
#if USAR_MINMAX
        case T_TMIN: case T_TMAX: case T_UMIN: case T_UMAX:
          telaMM(l, tela - T_TMIN);
          break;
#endif
#if USAR_TIMER
        case T_TIMER:
          l[0] = 'T'; l[1] = 'm'; l[2] = ' ';
          fmt2(l + 3, timerMin); l[5] = ':'; fmt2(l + 6, timerSeg);
          break;
#endif
      }
    }
    lcdTexto(1, l);
  } else if (modo == 8) {
    // Menu: B troca o item, A escolhe
    lcdTexto(0, "MENU    ");
    lcdTexto(1, "Brilho  \0Alarme  \0Timer   " + menuIds[menuIdx] * 9);
  } else {
    // Modos de ajuste
    const char *tit = "AJUSTAR ";
    if (modo == 6 || modo == 7) tit = "BRILHO  ";
    else if (modo >= 9 && modo <= 11) tit = "ALARME  ";
    else if (modo >= 12) tit = "TIMER   ";
    lcdTexto(0, tit);
    memset(l, ' ', 8); l[8] = 0;
    static const char NOMES[] = "HoraMin Dia Mes Ano Min Max Alm HoraMin Min Seg ";
    uint8_t c = campo();
    copiar(l, NOMES + c * 4, 4);
    if (c == 7) copiar(l + 5, aj[7] ? "Sim" : "Nao", 3);   // alarme ligado?
    else fmt2(l + 6, aj[c]);
    lcdTexto(1, l);
  }
}

// ---------- Setup / Loop ----------
void setup() {
  DDRB |= _BV(1);                        // backlight: saída
  PORTB &= ~_BV(1);
#if PWM_DIRETO
  TCCR1A = _BV(WGM10);                   // PWM de 8 bits, fase correta
  TCCR1B = _BV(CS11) | _BV(CS10);        // prescaler 64 (cerca de 490 Hz)
#endif
  eepromCarregar();
  luzAplicar(luzMin);
  PORTB |= _BV(7);                       // botão A: pull-up
  PORTA |= _BV(2);                       // botão B: pull-up
#if USAR_TOQUE
  DDRA |= _BV(3);                        // buzzer: saída
  BUZZER(0);
#endif

  menuIds[0] = 0;
#if USAR_ALARME
  menuIds[menuQtd++] = 1;
#endif
#if USAR_TIMER
  menuIds[menuQtd++] = 2;
#endif

  lcdIniciar();
  i2cIniciar();

  rtcLer();
  if (rtcOk && rtcParado) rtcEscrever(0, 0, 1, 1, 26);  // inicia o relógio se estiver parado
}

void loop() {
  uint16_t agora = millis();
  bool a = lerDeb(BOTAO_A_APERTADO(), aEst, aTm);
  bool b = lerDeb(BOTAO_B_APERTADO(), bEst, bTm);

#if USAR_TOQUE
  // Com alarme ou timer tocando, qualquer botão desliga o toque e o aperto não faz mais nada
  if (toque && ((a && !aAnt) || (b && !bAnt))) {
    pararToque();
    aLongoFeito = true; bLongoFeito = true;
    aAnt = a; bAnt = b;
    return;
  }
#endif

  // ----- Botão A -----
  if (a && !aAnt) {                       // apertou
    aInicio = agora; aLongoFeito = false;
    acenderLuz(); ultAcao = agora;
  }
  if (a && !aLongoFeito && (uint16_t)(agora - aInicio) >= TEMPO_LONGO) {  // segurou
    aLongoFeito = true;
    if (modo == 0) entrarAjuste();
    else sairAjuste(false);               // segurar de novo cancela
    ultAcao = agora;
  }
  if (!a && aAnt) {                       // soltou
    if (!aLongoFeito && modo != 0) proximoCampo();  // clique curto no ajuste ou no menu
  }
  aAnt = a;

  // ----- Botão B -----
  if (b && !bAnt) {                       // apertou
    bInicio = agora; bRep = agora; bLongoFeito = false;
    acenderLuz(); ultAcao = agora;
    if (modo != 0) acaoB();               // no ajuste e no menu, age na hora
  }
  if (b && modo != 0 && !bLongoFeito && (uint16_t)(agora - bInicio) > 500 && (uint16_t)(agora - bRep) > 150) {
    bRep = agora; acaoB(); ultAcao = agora;   // repete enquanto segura
  }
  if (b && modo == 0 && !bLongoFeito && (uint16_t)(agora - bInicio) >= TEMPO_LONGO) {   // segurou
    bLongoFeito = true;
    entrarMenu();
  }
  if (!b && bAnt && modo == 0 && !bLongoFeito) acaoB();   // clique curto: troca a tela ao soltar
  bAnt = b;

  // ----- Tempo limite do ajuste -----
  if (modo != 0 && (uint16_t)(agora - ultAcao) > TEMPO_INATIVO) sairAjuste(false);

  // ----- A linha 2 volta para a data (ou para o timer) depois de um tempo sem apertar botões -----
  if (modo == 0 && tela != telaInicial() && (uint16_t)(agora - ultAcao) > TEMPO_VOLTA_DATA) tela = telaInicial();
#if USAR_TIMER
  if (tela == T_TIMER && timerEstado == 0) tela = T_DATA;   // o timer acabou ou foi cancelado
#endif

  // ----- Toque do alarme/timer e brilho do backlight -----
#if USAR_TOQUE
  if (toque) {
    if ((uint16_t)(agora - toqueInicio) >= (toque == 1 ? 60000u : 30000u)) {
      pararToque();
    } else {
      uint8_t fase = (agora >> 7) & 7;                 // dois bipes curtos a cada ~1 s
      bool bip = fase < 2 || fase == 3 || fase == 4;
      BUZZER(bip);
      luzAplicar(bip ? 10 : luzMin);
    }
  } else
#endif
  {
    if (modo == 0) {
      if (luzLigada && (uint16_t)(agora - luzInicio) >= TEMPO_LUZ) {   // acabou o tempo: volta ao brilho mínimo
        luzLigada = false;
        luzAplicar(luzMin);
      }
    } else {
      // no ajuste, a luz mostra o nível que está sendo ajustado
      luzAplicar(modo == 6 ? aj[5] : (modo == 7 ? aj[6] : luzMax));
    }
  }

  // ----- DHT22 a cada 3 s -----
  if ((uint16_t)(agora - ultDHT) >= 3000) {
    ultDHT = agora;
    int t, u;
    if (lerDHT(t, u)) {
      temp10 = t; umid10 = u; dhtOk = true;
#if USAR_MINMAX
      mmAtualizar();
#endif
    }
  }

  // ----- Lê o RTC, trata alarme e timer e atualiza o display (a cada 250 ms) -----
  if ((uint16_t)(agora - ultDesenho) >= 250) {
    ultDesenho = agora;
    rtcLer();
    verificarEventos();
    desenhar();
  }
}
