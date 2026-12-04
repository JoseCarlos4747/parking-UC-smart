#include <Wire.h>
#include <LiquidCrystal_I2C.h>
#include <Servo.h>

LiquidCrystal_I2C lcd(0x27, 16, 2);
Servo barrera;

// Entradas y salidas
const uint8_t IR_ENTRADA  = 2;
const uint8_t IR_SALIDA   = 3;
const uint8_t PIN_SERVO   = 4;
const uint8_t PIN_LED_LDR = 8;
const uint8_t PIN_LDR     = A0;

// Parametros del estacionamiento y sensor de luz
const uint8_t CAPACIDAD      = 4;
const uint8_t ANGULO_CERRADA = 0;
const uint8_t ANGULO_ABIERTA = 90;
const uint8_t DETECTADO      = LOW;
const int UMBRAL_OSCURIDAD   = 150; 

// Tiempos no bloqueantes (ms)
const uint8_t ANCHO_LCD                 = 16;
const unsigned long ESPERA_MS             = 5000;
const unsigned long PERIODO_MUESTREO_MS   = 25;
const unsigned long PERIODO_TELEMETRIA_MS = 1000;
const unsigned long MAX_OBSTRUCCION_MS    = 8000;

enum Estado {
  REPOSO,
  ENTRANDO,
  SALIENDO,
  FIN_ENTRADA,
  FIN_SALIDA,
  BLOQUEADO,
  FALLA_SEGURA
};

Estado estado = REPOSO;
Estado estadoAnterior = FALLA_SEGURA;

uint8_t libres = CAPACIDAD;
int lecturaLDR = 0;
bool luzBaja = false;

unsigned long ultimaDeteccion = 0;
unsigned long tMuestra = 0;
unsigned long tInforme = 0;
unsigned long tObstruccion = 0;
bool obstruccionActiva = false;
bool pantallaSucia = true;
char mensajeActivo[ANCHO_LCD + 1] = "";

const char* textoEstado(Estado e) {
  switch (e) {
    case REPOSO:       return "REPOSO";
    case ENTRANDO:     return "ENTRANDO";
    case SALIENDO:     return "SALIENDO";
    case FIN_ENTRADA:  return "FIN_ENT";
    case FIN_SALIDA:   return "FIN_SAL";
    case BLOQUEADO:    return "BLOQUEADO";
    case FALLA_SEGURA: return "SEGURO";
    default:           return "ERR";
  }
}

void prepararMensaje(const __FlashStringHelper* textoFlash) {
  strncpy_P(mensajeActivo, (PGM_P)textoFlash, ANCHO_LCD);
  mensajeActivo[ANCHO_LCD] = '\0';
}

void dibujarFilaInferior() {
  char ventana[ANCHO_LCD + 1];
  int len = strlen(mensajeActivo);

  for (uint8_t i = 0; i < ANCHO_LCD; i++) {
    ventana[i] = (i < len) ? mensajeActivo[i] : ' ';
  }
  ventana[ANCHO_LCD] = '\0';

  lcd.setCursor(0, 1);
  lcd.print(ventana);
}

void mostrar(const __FlashStringHelper* mensaje) {
  prepararMensaje(mensaje);

  lcd.setCursor(0, 0);
  lcd.print(F("Libres: "));
  lcd.print(libres);
  lcd.print(F("/"));
  lcd.print(CAPACIDAD);
  lcd.print(F("    "));

  dibujarFilaInferior();
  pantallaSucia = false;
}

void cerrarBarrera() {
  barrera.write(ANGULO_CERRADA);
  estado = REPOSO;
  pantallaSucia = true;
  if (libres == 0) {
    mostrar(F("PARKING LLENO"));
  } else {
    mostrar(F("¡BIENVENIDOS!"));
  }
}

void actualizarLuz(int valorADC) {
  // Con LDR a 5V y 10k a GND: tapa la LDR -> baja el valor ADC; ilumina -> sube
  luzBaja = (valorADC <= UMBRAL_OSCURIDAD);
  digitalWrite(PIN_LED_LDR, luzBaja ? HIGH : LOW);
}

void actualizarPantalla() {
  if (pantallaSucia || estado != estadoAnterior) {
    if (estado == REPOSO) {
      if (libres == 0) mostrar(F("PARKING LLENO"));
      else mostrar(F("BIENVENIDO"));
    } else if (estado == ENTRANDO) {
      mostrar(F("ENTRANDO AUTO"));
    } else if (estado == SALIENDO) {
      mostrar(F("SALIENDO AUTO"));
    } else if (estado == BLOQUEADO) {
      mostrar(F("PARKING LLENO"));
    } else if (estado == FALLA_SEGURA) {
      mostrar(F("FALLA DE SENSORES"));
    }
    estadoAnterior = estado;
  }
}

void enviarTelemetria(unsigned long ahora) {
  if (ahora - tInforme >= PERIODO_TELEMETRIA_MS) {
    tInforme = ahora;
    Serial.print(F("PARK;libres="));
    Serial.print(libres);
    Serial.print(F(";cap="));
    Serial.print(CAPACIDAD);
    Serial.print(F(";ldr="));
    Serial.print(lecturaLDR);
    Serial.print(F(";luz_baja="));
    Serial.print(luzBaja ? 1 : 0);
    Serial.print(F(";estado="));
    Serial.println(textoEstado(estado));
  }
}

bool verificarFallaSensores(unsigned long ahora, bool entrada, bool salida) {
  if (entrada || salida) {
    if (!obstruccionActiva) {
      obstruccionActiva = true;
      tObstruccion = ahora;
    } else if (ahora - tObstruccion >= MAX_OBSTRUCCION_MS) {
      return true;
    }
  } else {
    obstruccionActiva = false;
  }
  return false;
}

void actualizarMaquina(unsigned long ahora, bool entrada, bool salida) {
  if (entrada || salida) {
    ultimaDeteccion = ahora;
  }

  if (verificarFallaSensores(ahora, entrada, salida)) {
    if (estado != FALLA_SEGURA) {
      barrera.write(ANGULO_CERRADA);
      estado = FALLA_SEGURA;
      pantallaSucia = true;
    }
  }

  switch (estado) {
    case FALLA_SEGURA:
      barrera.write(ANGULO_CERRADA);
      if (!entrada && !salida && !obstruccionActiva) {
        cerrarBarrera();
      }
      break;

    case REPOSO:
      if (entrada && !salida) {
        if (libres > 0) {
          estado = ENTRANDO;
          barrera.write(ANGULO_ABIERTA);
          pantallaSucia = true;
        } else {
          estado = BLOQUEADO;
          pantallaSucia = true;
        }
      } else if (salida && !entrada) {
        if (libres < CAPACIDAD) {
          estado = SALIENDO;
          barrera.write(ANGULO_ABIERTA);
          pantallaSucia = true;
        } else {
          estado = BLOQUEADO;
          pantallaSucia = true;
        }
      }
      break;

    case ENTRANDO:
      if (salida) {
        estado = FIN_ENTRADA;
      } else if (!entrada && (ahora - ultimaDeteccion >= ESPERA_MS)) {
        cerrarBarrera();
      }
      break;

    case SALIENDO:
      if (entrada) {
        estado = FIN_SALIDA;
      } else if (!salida && (ahora - ultimaDeteccion >= ESPERA_MS)) {
        cerrarBarrera();
      }
      break;

    case FIN_ENTRADA:
      if (!entrada && !salida) {
        if (libres > 0) libres--;
        cerrarBarrera();
      }
      break;

    case FIN_SALIDA:
      if (!entrada && !salida) {
        if (libres < CAPACIDAD) libres++;
        cerrarBarrera();
      }
      break;

    case BLOQUEADO:
      if (!entrada && !salida) {
        cerrarBarrera();
      }
      break;
  }
}

void setup() {
  Serial.begin(9600);
  pinMode(IR_ENTRADA, INPUT);
  pinMode(IR_SALIDA, INPUT);
  pinMode(PIN_LED_LDR, OUTPUT);

  lcd.init();
  lcd.backlight();

  barrera.attach(PIN_SERVO);
  cerrarBarrera();
  Serial.println(F("Estacionamiento listo"));
}

void loop() {
  unsigned long ahora = millis();

  if (ahora - tMuestra >= PERIODO_MUESTREO_MS) {
    tMuestra = ahora;
    bool entrada = (digitalRead(IR_ENTRADA) == DETECTADO);
    bool salida  = (digitalRead(IR_SALIDA) == DETECTADO);
    lecturaLDR = analogRead(PIN_LDR);

    actualizarLuz(lecturaLDR);
    actualizarMaquina(ahora, entrada, salida);
    actualizarPantalla();
  }

  enviarTelemetria(ahora);
}