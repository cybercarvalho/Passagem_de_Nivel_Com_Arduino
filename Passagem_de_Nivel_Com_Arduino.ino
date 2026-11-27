#include <EEPROM.h>
#include <Servo.h>
#include <stdlib.h>
#include <string.h>

#define Sensor1 8
#define Sensor2 9
#define LedCruzamentoVermelho1 3
#define LedCruzamentoVermelho2 4
#define LedSinaleiroVermelho 5
#define LedSinaleiroVerde 6
#define ServoCancela 7
#define EnderecoEEPROM 0
#define EnderecoCancelaMais 2
#define EnderecoCancelaMenos 3
#define EnderecoVelocidadeCancela 4
#define EnderecoTempoPiscaLed 5
#define EnderecoIdentificadorPisca 7
#define IdentificadorPisca 0xA5
#define EnderecoTempoPosCancela 8
#define EnderecoIdentificadorPosCancela 10
#define IdentificadorPosCancela 0xA6
#define EnderecoTempoCancelaLevantada 11
#define EnderecoIdentificadorCancelaLevantada 13
#define IdentificadorCancelaLevantada 0xA7

Servo Cancela;
bool PassagemAtiva = false;
bool AbrindoCancela = false;
bool FechamentoPendente = false;
bool AguardandoLeds = false;
bool CancelaLevantada = false;
unsigned long TAnteriorCancelaLevantada = 0;
uint16_t TempoPosCancela = 5;
uint16_t TempoCancelaLevantada = 2;
unsigned long TAnteriorLeds = 0;
int UltimoTempoRestante = -1;
bool SensorAnterior = false;
unsigned long TAgora = 0, TAnterior1 = 0, TAnterior2 = 0;
unsigned long TAnteriorSerial = 0, TAnteriorServo = 0;
unsigned long TPrint = 5000;
unsigned int TempoEspera = 10;
uint16_t TempoPiscaLed = 250;
byte CancelaMais = 50, CancelaMenos = 50, VelocidadeCancela = 50;
int AnguloAtual = 90, AnguloDestino = 90;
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

void PrintaTempoCancelaLevantada()
{
    Serial.print(F("TempoCancelaLevantada="));
    Serial.println(TempoCancelaLevantada);
}

void PrintaTempoPosCancela()
{
    Serial.print(F("TempoPosCancela="));
    Serial.println(TempoPosCancela);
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
    Serial.println("---------COMANDOS---------");
    PrintaTempo();
    PrintaTempoPiscaLed();
    PrintaTempoPosCancela();
    PrintaTempoCancelaLevantada();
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
    /*
    Serial.print(F("Angulo comandado="));
    Serial.print(AnguloAtual);
    Serial.println(F(" graus"));
    */
    Serial.print(F("Sensor1 = porta "));
    Serial.print(Sensor1);
    Serial.print(F(" | Sensor2 = porta "));
    Serial.println(Sensor2);
    Serial.print(F("LedCruzamentoVermelho1 = porta ")); Serial.print(LedCruzamentoVermelho1);
    Serial.print(F(" | LedCruzamentoVermelho2 = porta ")); Serial.println(LedCruzamentoVermelho2);
    Serial.print(F("LedSinaleiroVermelho = porta ")); Serial.print(LedSinaleiroVermelho);
    Serial.print(F(" | LedSinaleiroVerde = porta ")); Serial.println(LedSinaleiroVerde);
    Serial.print(F("Servo = porta ")); Serial.println(ServoCancela);
    Serial.println();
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
        AnguloDestino = map(CancelaMais, 0, 100, 90, 180);
    else if (Endereco == EnderecoCancelaMenos)
        AnguloDestino = map(CancelaMenos, 0, 100, 90, 0);
    Serial.println(F("Configuracao gravada!"));
    if (!PassagemAtiva) PrintaValores();
}

void TrataComando()
{
    if (strcmp(BufferSerial, "TempoCancelaLevantada?") == 0) { PrintaTempoCancelaLevantada(); return; }
    if (strcmp(BufferSerial, "TempoPosCancela?") == 0) { PrintaTempoPosCancela(); return; }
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
    else if (strncmp(BufferSerial, "TempoCancelaLevantada=", 22) == 0)
    {
        char *Fim;
        long Novo = strtol(BufferSerial + 22, &Fim, 10);
        if (Fim != BufferSerial + 22 && *Fim == '\0' && Novo >= 0 && Novo <= 600)
        {
            if (TempoCancelaLevantada != Novo)
            {
                TempoCancelaLevantada = (uint16_t)Novo;
                EEPROM.put(EnderecoTempoCancelaLevantada, TempoCancelaLevantada);
            }
            Serial.println(F("Configuracao gravada!"));
            PrintaTempoCancelaLevantada();
        }
        else Serial.println(F("TempoCancelaLevantada invalido! Use inteiro de 0 a 600."));
    }
    else if (strncmp(BufferSerial, "TempoPosCancela=", 16) == 0)
    {
        char *Fim;
        long Novo = strtol(BufferSerial + 16, &Fim, 10);
        if (Fim != BufferSerial + 16 && *Fim == '\0' && Novo >= 0 && Novo <= 600)
        {
            if (TempoPosCancela != Novo)
            {
                TempoPosCancela = (uint16_t)Novo;
                EEPROM.put(EnderecoTempoPosCancela, TempoPosCancela);
            }
            Serial.println(F("Configuracao gravada!"));
            PrintaTempoPosCancela();
        }
        else Serial.println(F("TempoPosCancela invalido! Use inteiro de 0 a 600."));
    }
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

void TrataCancela()
{
    unsigned long IntervaloServo = map(VelocidadeCancela, 0, 100, 100, 4);
    if (AnguloAtual != AnguloDestino && Timer(IntervaloServo, &TAnteriorServo))
    {
        if (AnguloAtual < AnguloDestino) AnguloAtual++;
        else AnguloAtual--;
        Cancela.write(AnguloAtual);
        CancelaLevantada = false;
    }
}

// Usa a mesma rotina de movimento do loop nos dois sentidos.
void MoveCancelaInicializacao(int Destino)
{
    AnguloDestino = Destino;
    TAgora = millis();
    TAnteriorServo = TAgora;
    while (AnguloAtual != AnguloDestino)
    {
        TAgora = millis();
        TrataCancela();
    }
}

void InicializaCancela()
{
    int Aberta = map(CancelaMais, 0, 100, 90, 180);
    int Fechada = map(CancelaMenos, 0, 100, 90, 0);

    Serial.println(F("Inicializando cancela..."));
    AnguloAtual = Aberta;
    AnguloDestino = Aberta;
    Cancela.write(AnguloAtual);
    Cancela.attach(ServoCancela);
    delay(1000);

    Serial.println(F("Fechando cancela..."));
    MoveCancelaInicializacao(Fechada);
    delay(500);

    Serial.println(F("Abrindo cancela..."));
    MoveCancelaInicializacao(Aberta);
    TAnteriorServo = millis();
    CancelaLevantada = true;
    TAnteriorCancelaLevantada = millis();
    Serial.println(F("Cancela inicializada!"));
}

void setup()
{
    pinMode(Sensor1, INPUT_PULLUP);
    pinMode(Sensor2, INPUT_PULLUP);
    pinMode(LedCruzamentoVermelho1, OUTPUT);
    pinMode(LedCruzamentoVermelho2, OUTPUT);
    pinMode(LedSinaleiroVermelho, OUTPUT);
    pinMode(LedSinaleiroVerde, OUTPUT);
    digitalWrite(LedCruzamentoVermelho1, LOW);
    digitalWrite(LedCruzamentoVermelho2, LOW);
    digitalWrite(LedSinaleiroVermelho, LOW);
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
    EEPROM.get(EnderecoTempoPosCancela, TempoPosCancela);
    if (EEPROM.read(EnderecoIdentificadorPosCancela) != IdentificadorPosCancela || TempoPosCancela > 600)
    {
        TempoPosCancela = 5;
        EEPROM.put(EnderecoTempoPosCancela, TempoPosCancela);
        EEPROM.update(EnderecoIdentificadorPosCancela, IdentificadorPosCancela);
    }
    EEPROM.get(EnderecoTempoCancelaLevantada, TempoCancelaLevantada);
    if (EEPROM.read(EnderecoIdentificadorCancelaLevantada) != IdentificadorCancelaLevantada || TempoCancelaLevantada > 600)
    {
        TempoCancelaLevantada = 2;
        EEPROM.put(EnderecoTempoCancelaLevantada, TempoCancelaLevantada);
        EEPROM.update(EnderecoIdentificadorCancelaLevantada, IdentificadorCancelaLevantada);
    }
    CancelaMais = LePercentual(EnderecoCancelaMais);
    CancelaMenos = LePercentual(EnderecoCancelaMenos);
    VelocidadeCancela = LePercentual(EnderecoVelocidadeCancela);
    InicializaCancela();
    PrintaValores();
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
        if (AbrindoCancela || AguardandoLeds)
        {
            FechamentoPendente = true;
            UltimoTempoRestante = -1;
        }
        if (!PassagemAtiva)
        {
            PassagemAtiva = true;
            UltimoTempoRestante = -1;
            Serial.println(F("Trem detectado!"));
            if (CancelaLevantada && millis() - TAnteriorCancelaLevantada < max(40UL, TempoCancelaLevantada * 1000UL))
            {
                AbrindoCancela = true;
                FechamentoPendente = true;
            }
            else AnguloDestino = map(CancelaMenos, 0, 100, 90, 0);
            digitalWrite(LedSinaleiroVerde, LOW);
            digitalWrite(LedSinaleiroVermelho, HIGH);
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
        if (!AbrindoCancela)
        {
            PrintaContagemRegressiva();
            if (!SensorAtivo && AnguloAtual == map(CancelaMenos, 0, 100, 90, 0) &&
                TAgora - TAnterior2 >= TempoEspera * 1000UL)
            {
                AbrindoCancela = true;
                CancelaLevantada = false;
                AnguloDestino = map(CancelaMais, 0, 100, 90, 180);
                Serial.println(F("Abrindo cancela..."));
            }
        }
    }
    // Durante a abertura, nenhuma nova deteccao inverte o movimento.
    if (PassagemAtiva)
        AnguloDestino = AbrindoCancela ? map(CancelaMais, 0, 100, 90, 180) :
                                        map(CancelaMenos, 0, 100, 90, 0);
    TrataCancela();

    if (PassagemAtiva && AbrindoCancela)
    {
        int Aberta = map(CancelaMais, 0, 100, 90, 180);
        AnguloDestino = Aberta;
        if (AnguloAtual != Aberta)
        {
            AguardandoLeds = false;
            CancelaLevantada = false;
        }
        else
        {
            if (!CancelaLevantada)
            {
                CancelaLevantada = true;
                TAnteriorCancelaLevantada = millis();
                Serial.print(F("Cancela levantada: tempo minimo = "));
                Serial.print(TempoCancelaLevantada);
                Serial.println(F("s"));
            }
        if (FechamentoPendente)
        {
            if (millis() - TAnteriorCancelaLevantada >= max(40UL, TempoCancelaLevantada * 1000UL))
            {
                FechamentoPendente = false;
                CancelaLevantada = false;
                AbrindoCancela = false;
                AguardandoLeds = false;
                UltimoTempoRestante = -1;
                TAnterior2 = millis();
                AnguloDestino = map(CancelaMenos, 0, 100, 90, 0);
                Serial.println(F("Nova deteccao: fechando cancela."));
            }
        }
        else if (!AguardandoLeds)
        {
            AguardandoLeds = true;
            TAnteriorLeds = millis();
            Serial.print(F("Cancela aberta: aguardando "));
            Serial.print(TempoPosCancela);
            Serial.println(F("s para liberar os LEDs."));
        }
        else if (millis() - TAnteriorLeds >= TempoPosCancela * 1000UL &&
                 millis() - TAnteriorCancelaLevantada >= TempoCancelaLevantada * 1000UL)
        {
            PassagemAtiva = false;
            AbrindoCancela = false;
            AguardandoLeds = false;
            TAnteriorSerial = millis();
            digitalWrite(LedCruzamentoVermelho1, LOW);
            digitalWrite(LedCruzamentoVermelho2, LOW);
            digitalWrite(LedSinaleiroVermelho, LOW);
            digitalWrite(LedSinaleiroVerde, HIGH);
            Serial.println(F("Passagem liberada!"));
        }
        }
    }
    // Atualiza o Monitor Serial a cada 5000 ms.
    if (!PassagemAtiva && Timer(TPrint, &TAnteriorSerial)) PrintaValores();
}