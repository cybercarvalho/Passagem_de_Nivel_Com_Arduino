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
#define EnderecoGiro_A 2
#define EnderecoGiro_B 3
#define EnderecoVelocidade_A 4
#define EnderecoVelocidade_B 15
#define EnderecoTempoPiscaLed 5
#define EnderecoIdentificadorPisca 7
#define IdentificadorPisca 0xA5
#define EnderecoTempoPosCancela 8
#define EnderecoIdentificadorPosCancela 10
#define IdentificadorPosCancela 0xA6
#define EnderecoTempoCancelaLevantada 11
#define EnderecoIdentificadorCancelaLevantada 13
#define IdentificadorCancelaLevantada 0xA7
#define EnderecoInversao 14

Servo Cancela;
bool Inversao = false;
bool PassagemAtiva = false;
bool DescendoCancela = false;
bool AguardandoLeds = false;
bool CancelaLevantada = false;
unsigned long TAnteriorCancelaLevantada = 0;
uint16_t TempoPosCancela = 5;
uint16_t TempoCancelaLevantada = 2;
unsigned long TAnteriorLeds = 0;
int UltimoTempoRestante = -1;
int UltimoTempoCancelaLevantada = -1;
int UltimoTempoLeds = -1;
bool SensorAnterior = false;
unsigned long TAgora = 0, TAnterior1 = 0, TAnterior2 = 0;
unsigned long TAnteriorSerial = 0, TAnteriorServo = 0;
unsigned long TPrint = 5000;
unsigned int TempoEspera = 10;
uint16_t TempoPiscaLed = 250;
byte Giro_A = 50, Giro_B = 50, Velocidade_A = 50, Velocidade_B = 50;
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

void PrintaTempoRestante(const __FlashStringHelper *Mensagem, uint16_t Tempo, unsigned long Inicio, int &Ultimo)
{
    unsigned long Total = Tempo * 1000UL;
    unsigned long Decorrido = millis() - Inicio;
    int Restante = (Decorrido >= Total) ? 0 : (Total - Decorrido + 999UL) / 1000UL;
    if (Restante != Ultimo)
    {
        Ultimo = Restante;
        Serial.print(Mensagem);
        Serial.print(Restante);
        Serial.println(F("s"));
    }
}

int AnguloLevantada()
{
    return Inversao ? map(Giro_A, 0, 100, 90, 180) : map(Giro_B, 0, 100, 90, 0);
}

int AnguloAbaixada()
{
    return Inversao ? map(Giro_B, 0, 100, 90, 0) : map(Giro_A, 0, 100, 90, 180);
}

void PrintaValores()
{
    Serial.println("---------------COMANDOS------------------");
    PrintaTempo();
    PrintaTempoPiscaLed();
    PrintaTempoPosCancela();
    PrintaTempoCancelaLevantada();
    Serial.print(F("Inversao="));Serial.println(Inversao ? 1 : 0);
    Serial.print(F("Giro_A="));Serial.println(Giro_A);
    //Serial.print(F("% | Abaixada: "));
    //Serial.print(map(Giro_A, 0, 100, 90, 180));
    //Serial.println(F(" graus"));
    Serial.print(F("Giro_B="));Serial.println(Giro_B);
    //Serial.print(F("% | Levantada: "));
    //Serial.print(map(Giro_B, 0, 100, 90, 0));
    //Serial.println(F(" graus"));
    Serial.print(F("Velocidade_A="));Serial.print(Velocidade_A);Serial.println(F("%"));
    Serial.print(F("Velocidade_B="));Serial.print(Velocidade_B);Serial.println(F("%"));
    Serial.println("-----------------------------------------");
}

void PrintaConfiguracaoPorta()
{
    Serial.println("---------CONFIGURAÇÃO DAS PORTAS---------");
    Serial.print("LedCruzamentoVermelho1 = porta "); Serial.println(LedCruzamentoVermelho1);
    Serial.print("LedCruzamentoVermelho2 = porta "); Serial.println(LedCruzamentoVermelho2);
    Serial.print("LedSinaleiroVermelho   = porta "); Serial.println(LedSinaleiroVermelho);
    Serial.print("ledSinaleiroVerde      = porta "); Serial.println(LedSinaleiroVerde);
    Serial.print("Servo                  = porta "); Serial.println(ServoCancela);
    Serial.print("Sensor1                = porta ");Serial.println(Sensor1);
    Serial.print("Sensor2                = porta ");Serial.println(Sensor2);
    
    Serial.println("-----------------------------------------");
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
    if (Endereco == EnderecoGiro_A)
        AnguloDestino = map(Giro_A, 0, 100, 90, 180);
    else if (Endereco == EnderecoGiro_B)
        AnguloDestino = map(Giro_B, 0, 100, 90, 0);
    Serial.println(F("Configuracao gravada!"));
    if (!PassagemAtiva) PrintaValores();
}

void TrataComando()
{
    if (strcmp(BufferSerial, "Inversao?") == 0)
    {
        Serial.print(F("Inversao=")); Serial.println(Inversao ? 1 : 0);
        return;
    }
    if (strncmp(BufferSerial, "Inversao=", 9) == 0)
    {
        if (strcmp(BufferSerial + 9, "0") != 0 && strcmp(BufferSerial + 9, "1") != 0)
        {
            Serial.println(F("Inversao invalida! Use 0 ou 1."));
            return;
        }
        if (PassagemAtiva || digitalRead(Sensor1) == LOW || digitalRead(Sensor2) == LOW)
        {
            Serial.println(F("Aguarde a passagem ser liberada!"));
            return;
        }
        Inversao = BufferSerial[9] == '1';
        EEPROM.update(EnderecoInversao, Inversao ? 1 : 0);
        AnguloDestino = AnguloAbaixada();
        Serial.println(F("Configuracao gravada!"));
        PrintaValores();
        return;
    }
    if (strcmp(BufferSerial, "TempoCancelaLevantada?") == 0) { PrintaTempoCancelaLevantada(); return; }
    if (strcmp(BufferSerial, "TempoPosCancela?") == 0) { PrintaTempoPosCancela(); return; }
    if (strcmp(BufferSerial, "Tempo?") == 0) { PrintaTempo(); return; }
    if (strcmp(BufferSerial, "TempoPiscaLed?") == 0) { PrintaTempoPiscaLed(); return; }
    if (strcmp(BufferSerial, "Giro_A?") == 0) { Serial.println(Giro_A); return; }
    if (strcmp(BufferSerial, "Giro_B?") == 0) { Serial.println(Giro_B); return; }
    if (strcmp(BufferSerial, "Velocidade_A?") == 0) { Serial.println(Velocidade_A); return; }
    if (strcmp(BufferSerial, "Velocidade_B?") == 0) { Serial.println(Velocidade_B); return; }
    if (strncmp(BufferSerial, "Giro_A=", 7) == 0)
        GravaPercentual(BufferSerial + 7, Giro_A, EnderecoGiro_A);
    else if (strncmp(BufferSerial, "Giro_B=", 7) == 0)
        GravaPercentual(BufferSerial + 7, Giro_B, EnderecoGiro_B);
    else if (strncmp(BufferSerial, "Velocidade_A=", 13) == 0)
        GravaPercentual(BufferSerial + 13, Velocidade_A, EnderecoVelocidade_A);
    else if (strncmp(BufferSerial, "Velocidade_B=", 13) == 0)
        GravaPercentual(BufferSerial + 13, Velocidade_B, EnderecoVelocidade_B);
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
    // A velocidade acompanha o destino angular, inclusive com Inversao.
    byte Velocidade = (AnguloDestino == map(Giro_A, 0, 100, 90, 180)) ? Velocidade_A : Velocidade_B;
    unsigned long IntervaloServo = map(Velocidade, 0, 100, 100, 4);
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
    int Aberta = AnguloAbaixada();
    int Fechada = AnguloLevantada();

    Serial.println(F("Inicializando cancela..."));
    AnguloAtual = Aberta;
    AnguloDestino = Aberta;
    Cancela.write(AnguloAtual);
    Cancela.attach(ServoCancela);
    delay(1000);

    Serial.println(Inversao ? F("Abaixando cancela...") : F("Levantando cancela..."));
    MoveCancelaInicializacao(Fechada);
    delay(500);

    Serial.println(Inversao ? F("Levantando cancela...") : F("Abaixando cancela..."));
    MoveCancelaInicializacao(Aberta);
    TAnteriorServo = millis();
    CancelaLevantada = false;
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
    Giro_A = LePercentual(EnderecoGiro_A);
    Giro_B = LePercentual(EnderecoGiro_B);
    Velocidade_A = LePercentual(EnderecoVelocidade_A);
    Velocidade_B = EEPROM.read(EnderecoVelocidade_B);
    if (Velocidade_B > 100)
    {
        Velocidade_B = Velocidade_A;
        EEPROM.update(EnderecoVelocidade_B, Velocidade_B);
    }
    byte ValorInversao = EEPROM.read(EnderecoInversao);
    Inversao = ValorInversao == 1;
    if (ValorInversao > 1) EEPROM.update(EnderecoInversao, 0);
    PrintaConfiguracaoPorta();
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
    int Levantada = AnguloLevantada();
    int Abaixada = AnguloAbaixada();

    if (SensorAtivo)
    {
        TAnterior2 = TAgora;
        if (DescendoCancela)
        {
            DescendoCancela = false;
            AguardandoLeds = false;
            CancelaLevantada = false;
            UltimoTempoRestante = -1;
            AnguloDestino = Levantada;
            Serial.println(Inversao ? F("Nova deteccao: invertendo para descida.") : F("Nova deteccao: invertendo para subida."));
        }
        if (!PassagemAtiva)
        {
            PassagemAtiva = true;
            DescendoCancela = false;
            AguardandoLeds = false;
            CancelaLevantada = false;
            UltimoTempoRestante = -1;
            Serial.println(F("Trem detectado!"));
            Serial.println(Inversao ? F("Abaixando cancela...") : F("Levantando cancela..."));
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
        AnguloDestino = DescendoCancela ? Abaixada : Levantada;
    }
    TrataCancela();

    if (PassagemAtiva && !DescendoCancela)
    {
        PrintaContagemRegressiva();
        if (AnguloAtual == Levantada)
        {
            if (!CancelaLevantada)
            {
                CancelaLevantada = true;
                TAnteriorCancelaLevantada = millis();
                UltimoTempoCancelaLevantada = -1;
            }
            PrintaTempoRestante(F("Tempo cancela levantada restante = "), TempoCancelaLevantada, TAnteriorCancelaLevantada, UltimoTempoCancelaLevantada);
            if (!SensorAtivo &&
                millis() - TAnterior2 >= TempoEspera * 1000UL &&
                millis() - TAnteriorCancelaLevantada >= max(40UL, TempoCancelaLevantada * 1000UL))
            {
                DescendoCancela = true;
                CancelaLevantada = false;
                AnguloDestino = Abaixada;
                Serial.println(Inversao ? F("Levantando cancela...") : F("Abaixando cancela..."));
            }
        }
    }
    if (PassagemAtiva && DescendoCancela && AnguloAtual == Abaixada)
    {
        bool JaAguardandoLeds = AguardandoLeds;
        if (!AguardandoLeds)
        {
            AguardandoLeds = true;
            TAnteriorLeds = millis();
            UltimoTempoLeds = -1;
            PrintaTempoRestante(F("Tempo LEDs restante = "), TempoPosCancela, TAnteriorLeds, UltimoTempoLeds);
        }
        else
        {
            PrintaTempoRestante(F("Tempo LEDs restante = "), TempoPosCancela, TAnteriorLeds, UltimoTempoLeds);
        }
        if (JaAguardandoLeds && millis() - TAnteriorLeds >= TempoPosCancela * 1000UL)
        {
            PassagemAtiva = false;
            DescendoCancela = false;
            AguardandoLeds = false;
            TAnteriorSerial = millis();
            digitalWrite(LedCruzamentoVermelho1, LOW);
            digitalWrite(LedCruzamentoVermelho2, LOW);
            digitalWrite(LedSinaleiroVermelho, LOW);
            digitalWrite(LedSinaleiroVerde, HIGH);
            Serial.println(F("Passagem liberada!"));
        }
    }
    if (!PassagemAtiva && Timer(TPrint, &TAnteriorSerial)) PrintaValores();
}