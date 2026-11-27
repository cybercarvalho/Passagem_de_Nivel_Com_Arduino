#include <EEPROM.h>
#include <avr/interrupt.h>
#include <util/atomic.h>
#include <stdlib.h>
#include <string.h>

#define Sensor1 8
#define Sensor2 9
#define LedCruzamentoVermelho1 3
#define LedCruzamentoVermelho2 4
#define LedSinaleiroVermelho3 5
#define LedSinaleiroVerde 6
#define ServoCancela 7
#define EnderecoEEPROM 0
#define EnderecoCancelaMais 2
#define EnderecoCancelaMenos 3
#define EnderecoVelocidadeCancela 4
#define EnderecoTempoPiscaLed 5
#define EnderecoIdentificadorPisca 7
#define IdentificadorPisca 0xA5


bool PassagemAtiva = false;
int UltimoTempoRestante = -1;
bool SensorAnterior = false;
unsigned long TAgora = 0, TAnterior1 = 0, TAnterior2 = 0;
unsigned long TAnteriorSerial = 0;
unsigned long TPrint = 5000;
unsigned int TempoEspera = 10;
uint16_t TempoPiscaLed = 250;
byte CancelaMais = 50, CancelaMenos = 50, VelocidadeCancela = 50;
// Timer1: 16 MHz / 8 = 2 MHz (0,5 us por tick).
const uint16_t PeriodoServo = 40000;
const uint16_t PulsoMinimo = 1088;
const uint16_t PulsoMaximo = 4800;
const uint16_t PulsoCentro = 2944;
volatile uint16_t PulsoAtual = PulsoCentro;
volatile uint16_t PulsoDestino = PulsoCentro;
volatile uint16_t PassoServo = 8;
volatile bool PulsoAlto = false;

uint16_t PulsoCancela(bool Aberta)
{
    uint16_t Deslocamento = (1856UL * (Aberta ? CancelaMais : CancelaMenos)) / 100;
    return Aberta ? PulsoCentro + Deslocamento : PulsoCentro - Deslocamento;
}

void DefineDestinoServo(uint16_t Destino)
{
    ATOMIC_BLOCK(ATOMIC_RESTORESTATE) { PulsoDestino = Destino; }
}

void AtualizaVelocidadeServo()
{
    // 0%: 4 ticks/quadro; 100%: 104 ticks/quadro.
    // Aproximadamente 18,56 s a 0,72 s para o curso completo.
    uint16_t Passo = 4 + VelocidadeCancela;
    ATOMIC_BLOCK(ATOMIC_RESTORESTATE) { PassoServo = Passo; }
}

// D7 = PD7 no ATmega328P. Compare A agenda as duas bordas.
ISR(TIMER1_COMPA_vect)
{
    if (PulsoAlto)
    {
        PORTD &= ~_BV(PD7);
        OCR1A += PeriodoServo - PulsoAtual;
        PulsoAlto = false;
    }
    else
    {
        uint16_t Atual = PulsoAtual;
        uint16_t Destino = PulsoDestino;
        uint16_t Passo = PassoServo;
        if (Atual < Destino)
            Atual += (Destino - Atual < Passo) ? Destino - Atual : Passo;
        else if (Atual > Destino)
            Atual -= (Atual - Destino < Passo) ? Atual - Destino : Passo;
        PulsoAtual = Atual;
        PORTD |= _BV(PD7);
        OCR1A += Atual;
        PulsoAlto = true;
    }
}

void IniciaTimerServo(uint16_t Inicial)
{
    pinMode(ServoCancela, OUTPUT);
    digitalWrite(ServoCancela, LOW);
    AtualizaVelocidadeServo();
    ATOMIC_BLOCK(ATOMIC_RESTORESTATE)
    {
        TCCR1A = 0;
        TCCR1B = 0;
        TIMSK1 = 0;
        TCNT1 = 0;
        PulsoAtual = Inicial;
        PulsoDestino = Inicial;
        PulsoAlto = false;
        OCR1A = 100;
        TIFR1 = _BV(OCF1A);
        TIMSK1 = _BV(OCIE1A);
        TCCR1B = _BV(CS11);
    }
}
char BufferSerial[32];
byte IndiceSerial = 0;
bool BufferInvalido = false;

bool Timer(unsigned long TEstouro, unsigned long *TAnterior)
{
    if (TAgora - *TAnterior >= TEstouro)
    {
        *TAnterior = TAgora;
        return true;
    }
    return false;
}

byte LePercentual(int Endereco)
{
    byte Valor = EEPROM.read(Endereco);
    if (Valor > 100)
    {
        Valor = 50;
        EEPROM.update(Endereco, Valor);
    }
    return Valor;
}

void PrintaTempo()
{
    Serial.print(F("Tempo="));
    Serial.print(TempoEspera);
    Serial.println(F("s"));
}

void PrintaTempoPiscaLed()
{
    Serial.print(F("TempoPiscaLed="));
    Serial.print(TempoPiscaLed);
    Serial.println(F("ms"));
}

void PrintaContagemRegressiva()
{
    unsigned long Total = TempoEspera * 1000UL;
    unsigned long Decorrido = TAgora - TAnterior2;
    int Restante = (Decorrido >= Total) ? 0 :
        (Total - Decorrido + 999UL) / 1000UL;
    if (Restante != UltimoTempoRestante)
    {
        UltimoTempoRestante = Restante;
        Serial.print(F("Tempo restante = "));
        Serial.print(Restante);
        Serial.println(F("s"));
    }
}

void PrintaValores()
{   
    Serial.println("----------------COMANDOS-----------------");
    PrintaTempo();
    PrintaTempoPiscaLed();
    Serial.print(F("Cancela+="));
    Serial.print(CancelaMais);
    Serial.print(F("% | Aberta: "));
    Serial.print(map(CancelaMais, 0, 100, 90, 180));
    Serial.println(F(" graus"));
    Serial.print(F("Cancela-="));
    Serial.print(CancelaMenos);
    Serial.print(F("% | Fechada: "));
    Serial.print(map(CancelaMenos, 0, 100, 90, 0));
    Serial.println(F(" graus"));
    Serial.print(F("VelocidadeCancela="));
    Serial.print(VelocidadeCancela);
    Serial.println(F("%"));
    Serial.println("-----------------------------------------");
}
void PrintaConfiguracaoPortas()
{
    
    Serial.println("----------------CONFIGURAÇÃO DAS PORTAS-------------------------");
    Serial.print(F("LedCruzamentoVermelho1 = porta ")); Serial.println(LedCruzamentoVermelho1);
    Serial.print(F("LedCruzamentoVermelho2 = porta ")); Serial.println(LedCruzamentoVermelho2);
    Serial.print(F("LedSinaleiroVermelho   = porta ")); Serial.println(LedSinaleiroVermelho3);
    Serial.print(F("LedSinaleiroVerde      = porta ")); Serial.println(LedSinaleiroVerde);
    Serial.print(F("Servo                  = porta ")); Serial.println(ServoCancela);
    Serial.print("Sensor1                = porta ");Serial.println(Sensor1);
    Serial.print("Sensor2                = porta ");Serial.println(Sensor2);
    
   
    
    Serial.println("----------------------------------------------------------------");
    delay(10000);
}

void GravaPercentual(const char *Texto, byte &Valor, int Endereco)
{
    char *Fim;
    long Novo = strtol(Texto, &Fim, 10);
    if (Fim == Texto || (*Fim != '\0' && strcmp(Fim, "%") != 0) ||
        Novo < 0 || Novo > 100)
    {
        Serial.println(F("Valor invalido! Use de 0 a 100, com ou sem %."));
        return;
    }
    Valor = (byte)Novo;
    EEPROM.update(Endereco, Valor);
    if (Endereco == EnderecoCancelaMais)
        DefineDestinoServo(PulsoCancela(true));
    else if (Endereco == EnderecoCancelaMenos)
        DefineDestinoServo(PulsoCancela(false));
    else if (Endereco == EnderecoVelocidadeCancela)
        AtualizaVelocidadeServo();
    Serial.println(F("Configuracao gravada!"));
    if (!PassagemAtiva) PrintaValores();
}

void TrataComando()
{
    if (strcmp(BufferSerial, "Tempo?") == 0) { PrintaTempo(); return; }
    if (strcmp(BufferSerial, "TempoPiscaLed?") == 0) { PrintaTempoPiscaLed(); return; }
    if (strcmp(BufferSerial, "Cancela+?") == 0) { Serial.println(CancelaMais); return; }
    if (strcmp(BufferSerial, "Cancela-?") == 0) { Serial.println(CancelaMenos); return; }
    if (strcmp(BufferSerial, "VelocidadeCancela?") == 0) { Serial.println(VelocidadeCancela); return; }
    if (strncmp(BufferSerial, "Cancela+=", 9) == 0)
        GravaPercentual(BufferSerial + 9, CancelaMais, EnderecoCancelaMais);
    else if (strncmp(BufferSerial, "Cancela-=", 9) == 0)
        GravaPercentual(BufferSerial + 9, CancelaMenos, EnderecoCancelaMenos);
    else if (strncmp(BufferSerial, "VelocidadeCancela=", 18) == 0)
        GravaPercentual(BufferSerial + 18, VelocidadeCancela, EnderecoVelocidadeCancela);
    else if (strncmp(BufferSerial, "TempoPiscaLed=", 14) == 0)
    {
        char *Fim;
        long Novo = strtol(BufferSerial + 14, &Fim, 10);
        if (Fim != BufferSerial + 14 && Novo >= 1 && Novo <= 65535L &&
            (*Fim == '\0' || strcmp(Fim, "ms") == 0))
        {
            if (TempoPiscaLed != Novo)
            {
                TempoPiscaLed = (uint16_t)Novo;
                EEPROM.put(EnderecoTempoPiscaLed, TempoPiscaLed);
            }
            Serial.println(F("Configuracao gravada!"));
            delay(5000);
            PrintaValores();
        }
        else Serial.println(F("TempoPiscaLed invalido! Use de 1 a 65535ms."));
    }
    else if (strncmp(BufferSerial, "Tempo=", 6) == 0)
    {
        char *Fim;
        long NovoTempo = strtol(BufferSerial + 6, &Fim, 10);
        if (Fim != BufferSerial + 6 &&
            NovoTempo >= 1 && NovoTempo <= 600 &&
            (*Fim == '\0' || strcmp(Fim, "s") == 0))
        {
            if (TempoEspera != NovoTempo)
            {
                TempoEspera = NovoTempo;
                EEPROM.put(EnderecoEEPROM, TempoEspera);
            }
            Serial.println(F("Configuracao gravada!"));
            delay(5000);
            PrintaValores();
        }
        else Serial.println(F("Tempo invalido! Use de 1 a 600s."));
    }
    else Serial.println(F("Comando desconhecido!"));
}

void TrataSerial()
{
    while (Serial.available() > 0)
    {
        char Caractere = Serial.read();
        if (Caractere == '\n' || Caractere == '\r')
        {
            if (BufferInvalido) Serial.println(F("Comando muito longo!"));
            else if (IndiceSerial > 0)
            {
                BufferSerial[IndiceSerial] = '\0';
                TrataComando();
            }
            IndiceSerial = 0;
            BufferInvalido = false;
        }
        else if (!BufferInvalido)
        {
            if (IndiceSerial < sizeof(BufferSerial) - 1)
                BufferSerial[IndiceSerial++] = Caractere;
            else BufferInvalido = true;
        }
    }
}

// Aguarda somente durante o autoteste; o Timer1 continua gerando pulsos.
void MoveCancelaInicializacao(uint16_t Destino)
{
    DefineDestinoServo(Destino);
    bool Chegou;
    do
    {
        ATOMIC_BLOCK(ATOMIC_RESTORESTATE) { Chegou = (PulsoAtual == Destino); }
    } while (!Chegou);
    delay(20);
}

void InicializaCancela()
{
    uint16_t Aberta = PulsoCancela(true);
    uint16_t Fechada = PulsoCancela(false);

    Serial.println(F("Inicializando cancela..."));
    IniciaTimerServo(Aberta);
    delay(1000);

    Serial.println(F("Fechando cancela..."));
    MoveCancelaInicializacao(Fechada);
    delay(500);

    Serial.println(F("Abrindo cancela..."));
    MoveCancelaInicializacao(Aberta);
    Serial.println(F("Cancela inicializada!"));
}

void setup()
{
    pinMode(Sensor1, INPUT_PULLUP);
    pinMode(Sensor2, INPUT_PULLUP);
    pinMode(LedCruzamentoVermelho1, OUTPUT);
    pinMode(LedCruzamentoVermelho2, OUTPUT);
    pinMode(LedSinaleiroVermelho3, OUTPUT);
    pinMode(LedSinaleiroVerde, OUTPUT);
    digitalWrite(LedCruzamentoVermelho1, LOW);
    digitalWrite(LedCruzamentoVermelho2, LOW);
    digitalWrite(LedSinaleiroVermelho3, LOW);
    digitalWrite(LedSinaleiroVerde, HIGH);
    Serial.begin(9600);
    Serial.println(F(">>> INICIALIZANDO ARDUINO <<<"));
    EEPROM.get(EnderecoEEPROM, TempoEspera);
    if (TempoEspera < 1 || TempoEspera > 600)
    {
        TempoEspera = 10;
        EEPROM.put(EnderecoEEPROM, TempoEspera);
    }
    EEPROM.get(EnderecoTempoPiscaLed, TempoPiscaLed);
    if (EEPROM.read(EnderecoIdentificadorPisca) != IdentificadorPisca || TempoPiscaLed == 0)
    {
        TempoPiscaLed = 250;
        EEPROM.put(EnderecoTempoPiscaLed, TempoPiscaLed);
        EEPROM.update(EnderecoIdentificadorPisca, IdentificadorPisca);
    }
    CancelaMais = LePercentual(EnderecoCancelaMais);
    CancelaMenos = LePercentual(EnderecoCancelaMenos);
    VelocidadeCancela = LePercentual(EnderecoVelocidadeCancela);
    PrintaConfiguracaoPortas();
    InicializaCancela();
    
    //PrintaValores();
}

void loop()
{
    TAgora = millis();
    TrataSerial();
    TAgora = millis();
    bool SensorAtivo = (digitalRead(Sensor1) == LOW) ||
                       (digitalRead(Sensor2) == LOW);
    if (SensorAtivo)
    {
        TAnterior2 = TAgora;
        if (!PassagemAtiva)
        {
            PassagemAtiva = true;
            UltimoTempoRestante = -1;
            Serial.println(F("Trem detectado!"));
            DefineDestinoServo(PulsoCancela(false));
            digitalWrite(LedSinaleiroVerde, LOW);
            digitalWrite(LedSinaleiroVermelho3, HIGH);
            digitalWrite(LedCruzamentoVermelho1, HIGH);
            digitalWrite(LedCruzamentoVermelho2, LOW);
            TAnterior1 = TAgora;
        }
        else if (!SensorAnterior)
        {
            UltimoTempoRestante = -1;
            Serial.println(F("Trem detectado novamente!"));
        }
    }
    SensorAnterior = SensorAtivo;
    if (PassagemAtiva)
    {
        if (Timer(TempoPiscaLed, &TAnterior1))
        {
            digitalWrite(LedCruzamentoVermelho1, !digitalRead(LedCruzamentoVermelho1));
            digitalWrite(LedCruzamentoVermelho2, !digitalRead(LedCruzamentoVermelho1));
        }
        PrintaContagemRegressiva();
        if (!SensorAtivo && (TAgora - TAnterior2 >= TempoEspera * 1000UL))
        {
            PassagemAtiva = false;
            TAnteriorSerial = TAgora;
            Serial.println(F("Passagem liberada!"));
            DefineDestinoServo(PulsoCancela(true));
            digitalWrite(LedCruzamentoVermelho1, LOW);
            digitalWrite(LedCruzamentoVermelho2, LOW);
            digitalWrite(LedSinaleiroVermelho3, LOW);
            digitalWrite(LedSinaleiroVerde, HIGH);
        }
    }
    // Atualiza o Monitor Serial a cada 5000 ms.
    if (!PassagemAtiva && Timer(TPrint, &TAnteriorSerial)) PrintaValores();
}