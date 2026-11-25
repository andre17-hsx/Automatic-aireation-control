// =====================================================
// INGELTRON S.A. - Mech. Aireator v2.4.0 (LoRaWAN Industrial)
//
// Placa: Heltec WiFi Kit 32 (V3) - ESP32-S3
// Framework: Heltec ESP32 (Board Manager)
// Dependencia: LoRaWan_APP (Nativa de Heltec)
//
// [v2.5.0] CAMBIOS:
//   - Se elimina el control automático de RPM (processRpmControl) y el jog
//     manual de acelerador con un solo botón: el operador pidió descartarlos.
//     El RPM sigue leyéndose y mostrándose en OLED, pero ya no comanda nada.
//   - Nueva variable configurable startAccelMs: tiempo que el acelerador se
//     mueve durante la secuencia de START (antes constante TIME_TO_START_X).
//     No todos los motores requieren el mismo recorrido físico del acelerador.
//   - startAccelMs se persiste en RTC memory y NVS (igual que antes targetRPM),
//     así que sobrevive cortes de energía y reinicios sin necesitar USB.
//
// [v2.6.0] CAMBIOS (posición de arranque aprendida por jog, no tipeada):
//   - El acelerador se mueve con un motor DC SIN sensor de posición. La
//     posición óptima de arranque no es la misma en todos los motores (más
//     viejos/nuevos), así que ya no tiene sentido "tipear" un tiempo: se
//     APRENDE moviendo el acelerador con el motor ya encendido, hasta que el
//     operador escucha/siente que quedó bien.
//   - Se retira el combo UP+DOWN ("ACEL. INICIAL" editable en pasos de 0.5s).
//     Ahora, con el motor CORRIENDO (START_SUCCESS), un solo toque de UP
//     acelera un pulso fijo PULSE_MS y DOWN desacelera el mismo pulso; cada
//     pulso ES la mutación de startAccelMs (+= o -= PULSE_MS, con
//     constrain a [START_ACCEL_MIN, START_ACCEL_MAX]). No hay contador de
//     pulsos aparte ni multiplicación.
//   - Local y remoto usan la MISMA función (startJog): downlink 0x03 = sube,
//     0x04 = baja, con el mismo efecto que los botones físicos. 0x05 (set
//     absoluto) queda solo para restablecer al default de fábrica (2000 ms);
//     ya no es la forma normal de ajustar (rango actualizado a 500-6625 ms).
//   - Persistencia: se aprende siempre en RAM; se persiste a NVS de forma
//     forzada en STOP y en paro inesperado (ambos ya llaman saveState()), y
//     además de forma periódica MIENTRAS CORRE si hay un ajuste sin guardar
//     (startAccelDirty), reutilizando periodicStateSaveIfNeeded(). Esto
//     cubre un corte abrupto del propio ESP32 (no del motor) a mitad de una
//     sesión de ajuste, sin escribir NVS de más cuando no hay cambios.

// =====================================================

// =====================================================
// [v2.4.1] CAMBIOS:
//   - buildStateByte() ahora distingue START_FAIL (código 4, el motor nunca
//     arrancó) de START_UNEXPECTED_OFF (código 6, NUEVO: el motor ya había
//     arrancado y se detuvo solo). Antes ambos casos se reportaban con el
//     mismo código 4, indistinguibles para la app/backend.
//   - Cambio aditivo: mismo tamaño de payload (7 bytes), misma posición del
//     byte 0, mismos valores 0/1/2/3/5 de antes sin modificar. Solo se agrega
//     el valor 6 como código nuevo. No requiere decoder de ChirpStack; el
//     backend solo necesita agregar el manejo del valor 6.
// =====================================================
//
// [EDITADO] v2.4.0 — Integración con la app de aireadores:
//   1. Región AU915 (sub-banda 1) en lugar de US915.
//   2. LoRaWAN activado (IOT_ENABLED = true) + devEui real.
//   3. Uplink de 7 bytes: se agrega un byte de flags con el SELECTOR,
//      imprescindible para que la app habilite el control remoto.
//   4. Uplink inmediato ante cambios de estado (no esperar los 60 s).
//   5. Fix: START_UNEXPECTED_OFF reportaba "arrancando" en vez de "falla".
// =====================================================

#include <Arduino.h>
#include <Preferences.h>
#define LORAWAN_ACTIVE
// [EDITADO] La red (ChirpStack + gateway) opera en AU915, no US915.
#define REGION_AU915
#define ACTIVE_CLASS CLASS_C
#include <Wire.h>
#include "HT_SSD1306Wire.h"
#include <LoRaWan_APP.h> 

// ===== FIRMA DE FIRMWARE =====
const char FIRMWARE_AUTHOR[] __attribute__((used)) = "Dev: Andre Aguirre / MIT Optimization";
const char FIRMWARE_BUILD[]  __attribute__((used)) = __DATE__ " " __TIME__;

// ===== DISPLAY OLED =====
extern SSD1306Wire display;

// ===== PINES =====
const int PIN_BATTERY      = 1; 
const int PIN_RELAY_EXC    = 6;
const int PIN_RELAY_START  = 5;
const int PIN_BTN_START    = 47;
const int PIN_BTN_STOP     = 48;
const int PIN_ACCEL_IN1    = 45;
const int PIN_ACCEL_IN2    = 46;
const int PIN_BTN_UP       = 3;
const int PIN_BTN_DOWN     = 2;
const int PIN_LIMIT_SW_MIN = 42;
const int PIN_RPM          = 26;
// [v2.3.0] Nuevos componentes físicos
// [v2.3.2] PIN_SELECTOR: SPDT externo entre 3V3 y GND (INPUT, sin pull-up):
//   HIGH=posición 3V3=MANUAL, LOW=posición GND=REMOTO.
const int PIN_SELECTOR     = 7;
const int PIN_ESTOP        = 4;   // Paro emergencia, contacto NO (INPUT_PULLUP): HIGH=reposo, LOW=enclavado

// ===== PARÁMETROS =====
float VOLTAGE_THRESHOLD   = 13.5;
int   MAX_ATTEMPTS        = 3;
int   START_TIME          = 3000;
int   WAIT_BETWEEN        = 5000;
float VOLTAGE_FACTOR      = 6.65;

const unsigned long TIME_TO_IDLE    = 8000;
const int MAGNETS_COUNT = 1;
const float RPM_THRESHOLD = 300.0;
const float VOLTAGE_START_MAX = 13;

// ===== MEDICIÓN DE RPM POR PERÍODO [v2.1.8] =====
const unsigned long RPM_STALE_TIMEOUT_US = 500000UL; // 500ms sin pulso nuevo -> motor detenido/muy lento
const float RPM_PERIOD_EMA_ALPHA = 0.25f;            // suaviza el PERÍODO
const float RPM_NOISE_CEILING = 5000.0f;             // techo absoluto para instRPM

// ===== SEÑAL FÍSICA DEL MOTOR =====
enum MotorSignal { MOTOR_OFF, MOTOR_CHARGING, MOTOR_RUNNING };

// ===== PARÁMETRO ACELERACIÓN INICIAL (aprendido en campo, por jog) =====
const unsigned long START_ACCEL_MIN = 500UL;  // 0.5 s
const unsigned long START_ACCEL_MAX = 6625UL; // 6.625 s (recorrido físico real del actuador)
// Pulso fijo del jog (0x03/0x04 remoto y botones UP/DOWN locales): duración
// del pulso físico Y, a la vez, el incremento/decremento de startAccelMs.
// Debe mover el actuador igual que START_MOVE_TO_STARTPOS (mismos pines
// setAcel), o el tiempo acumulado deja de corresponder al recorrido real.
const unsigned long PULSE_MS = 200UL;

// ===== FILTRO EMA VOLTAJE Y VALIDACIÓN =====
float currentFilteredVoltage = 0.0;
const float VOLTAGE_EMA_ALPHA        = 0.1;
const float VOLTAGE_EMA_ALPHA_CRANK  = 0.6;
bool  cranking = false;
const float ADC_SLOPE  =  1.2286;
const float ADC_OFFSET = -2.634;
int noiseStrikes = 0; 
const unsigned long VOLTAGE_STALE_TIMEOUT_MS = 3000; // 3s de lecturas inválidas -> asumir desconexión real
unsigned long lastValidVoltageTime = 0;

// ===== CONFIGURACIÓN LORAWAN =====
// [EDITADO] Activado: la app necesita la telemetría y el control remoto.
const bool IOT_ENABLED = true;
// devEui / appEui / appKey viven en lorawan_credentials.h (NO se sube al
// repositorio — ver lorawan_credentials.h.example para la plantilla).
#include "lorawan_credentials.h"
// [EDITADO] FIX CRÍTICO: eran arrays de 1 byte. El stack LoRaMac guarda
// ahí las session keys derivadas del join (16 bytes cada una) -> escribía fuera de
// rango -> "Guru Meditation Error: StoreProhibited". Deben ser de 16 bytes aunque
// se use OTAA (así los declaran los ejemplos de Heltec).
uint8_t nwkSKey[16] = { 0 };
uint8_t appSKey[16] = { 0 };
uint32_t devAddr = 0;
// [EDITADO] AU915 sub-banda 1: canales 0-7 (125 kHz) + canal 64 (500 kHz).
// El índice [4] habilita los canales de 500 kHz (0x0001 = canal 64). Esta máscara
// DEBE coincidir con la sub-banda configurada en el gateway, o el nodo no hará join.
uint16_t userChannelsMask[6] = { 0x00FF,0x0000,0x0000,0x0000,0x0001,0x0000 };
// [EDITADO] Región AU915 (antes LORAMAC_REGION_US915).
LoRaMacRegion_t loraWanRegion = LORAMAC_REGION_AU915;
DeviceClass_t  loraWanClass = CLASS_C;
uint32_t appTxDutyCycle = 8000;
bool overTheAirActivation = true;
bool loraWanAdr = true;
bool isTxConfirmed = false;
uint8_t appPort = 2;
uint8_t confirmedNbTrials = 4;
// [v2.3.3] Buffer de downlink: hasta 8 bytes. rxCommandLen=0 = sin comando pendiente.
uint8_t rxBuffer[8] = {0};
uint8_t rxCommandLen = 0;

// [EDITADO] Último estado/flags enviados, para disparar un uplink
// inmediato cuando algo cambia (y no esperar el ciclo de 60 s).
uint8_t lastTxState = 0xFF;
uint8_t lastTxFlags = 0xFF;
unsigned long lastForcedTx = 0;
const unsigned long MIN_FORCED_TX_INTERVAL = 10000UL; // 10 s mínimo entre envíos forzados

// ===== [v2.3.0] MODO DE CONTROL (SELECTOR MANUAL/REMOTO) =====
enum ControlMode { CONTROL_MANUAL, CONTROL_REMOTE };
ControlMode controlMode = CONTROL_MANUAL;

// ===== [v2.3.0] PARO DE EMERGENCIA =====
bool emergencyStop = false;

// ===== VARIABLES GLOBALES =====
bool engineRunning = false;
bool stopRequested = false;
unsigned long lastStartPress = 0;
unsigned long lastStopPress  = 0;
const int debounceDelay = 300;
unsigned long lastDisplayUpdate = 0;
const int DISPLAY_INTERVAL = 500;
float lastVoltageReading = 0.0;
bool showMotorAlreadyOff = false;
unsigned long motorAlreadyOffTimer = 0;
const unsigned long MOTOR_ALREADY_OFF_DURATION = 2000;

// [v2.1.8] Variables del ISR para medición de PERÍODO
volatile unsigned long lastPulsePeriodUs = 0;
volatile unsigned long lastPulseTimeUs   = 0;
volatile bool          newPulseAvailable = false;
float currentRPM                        = 0.0;
float filteredPeriodUs                  = 0.0f;
const unsigned long MIN_PULSE_INTERVAL_US = 2000UL;
portMUX_TYPE mux = portMUX_INITIALIZER_UNLOCKED;

unsigned long startAccelMs = 2000;
// [v2.6.0] Aprendizaje por jog: dirty=true hay un ajuste sin persistir aún
// (dispara el guardado periódico); jogPulseActive/jogPulseStart manejan el
// pulso físico de forma NO bloqueante (nada de delay() en loop()).
bool startAccelDirty       = false;
bool jogPulseActive        = false;
unsigned long jogPulseStart = 0;

enum StartState {
  START_IDLE, START_MOVE_TO_IDLE, START_MOVE_TO_STARTPOS, START_EXC_ON,
  START_CRANK_ON, START_CRANK_WAIT, START_WAIT_BETWEEN, START_SUCCESS,
  START_UNEXPECTED_OFF, START_FAIL
};
enum StopState {
  STOP_IDLE, STOP_MOVE_TO_IDLE, STOP_WAIT_ENGINE_OFF
};
StartState startState = START_IDLE;
StopState  stopState  = STOP_IDLE;
unsigned long stateStartTime = 0;
unsigned long lastPeriodicStateSave = 0;
const unsigned long PERIODIC_STATE_SAVE_MS = 1000;
int currentAttempt = 0;
bool prevBtnUp    = false;
bool prevBtnDown  = false;
bool prevBtnStop  = false;
bool prevBtnStart = false;
// =============================================================================
// [v2.1.3] PERSISTENCIA DE ESTADO EN RTC MEMORY Y NVS
// =============================================================================
#define STATE_MAGIC  0xA1B2C3D4
#define NVS_NAMESPACE "aireador_v2"

RTC_DATA_ATTR struct {
  uint32_t magic;
  int      startState;
  int      stopState;
  uint32_t startAccelMs;
  bool     engineRunning;
  bool     stopRequested;
  bool     emergencyStop;
  int      currentAttempt;
  uint32_t stateElapsedMs;
  uint32_t bootCount;
  uint32_t lastBootMs;
} rtcState;

void applyHardwareOutputs();
bool isTransientStartState(StartState s);
MotorSignal readMotorSignal();
bool isMotorPhysicallyRunning(MotorSignal sig);
bool isMotorPhysicallyStopped();
bool isMotorRunningMode();
void enterMotorSuccess(unsigned long now);
void leaveMotorRunningMode();
void handleEmergencyStop();
void readControlMode();
bool readEstopLatched();
void displayEmergencyStop(float voltage);
void saveState();

bool isTransientStartState(StartState s) {
  switch (s) {
    case START_MOVE_TO_IDLE: case START_MOVE_TO_STARTPOS: case START_EXC_ON:
    case START_CRANK_ON: case START_CRANK_WAIT: case START_WAIT_BETWEEN: return true;
    default: return false;
  }
}

unsigned long getActiveStateTimeoutCap() {
  if (stopRequested) {
    switch (stopState) {
      case STOP_MOVE_TO_IDLE:    return TIME_TO_IDLE;
      case STOP_WAIT_ENGINE_OFF: return 15000UL;
      default: return 0;
    }
  }
  switch (startState) {
    case START_MOVE_TO_IDLE:     return TIME_TO_IDLE;
    case START_MOVE_TO_STARTPOS: return startAccelMs;
    case START_EXC_ON:           return 1000UL;
    case START_CRANK_ON:         return (unsigned long)START_TIME;
    case START_CRANK_WAIT:       return 2000UL;
    case START_WAIT_BETWEEN:     return (unsigned long)WAIT_BETWEEN;
    default: return 0;
  }
}

void restoreStateStartTimeFromPersisted(unsigned long now) {
  unsigned long elapsed = rtcState.stateElapsedMs;
  unsigned long cap = getActiveStateTimeoutCap();
  if (cap > 0 && elapsed > cap) elapsed = cap;
  stateStartTime = now - elapsed;
  Serial.printf("[RTC] Fase restaurada: elapsed=%lu ms (cap=%lu)\n", elapsed, cap);
}

bool isActiveTimedState() {
  if (stopRequested && (stopState == STOP_MOVE_TO_IDLE || stopState == STOP_WAIT_ENGINE_OFF)) return true;
  switch (startState) {
    case START_MOVE_TO_IDLE: case START_MOVE_TO_STARTPOS: case START_EXC_ON:
    case START_CRANK_ON: case START_CRANK_WAIT: case START_WAIT_BETWEEN: return true;
    // [v2.6.0] Motor corriendo con un ajuste de jog sin persistir: dispara el
    // guardado periódico para sobrevivir un corte abrupto del ESP32 a mitad
    // de una sesión de ajuste. Sin cambios pendientes, no hay nada que salvar.
    case START_SUCCESS: return !stopRequested && startAccelDirty;
    default: return false;
  }
}

void periodicStateSaveIfNeeded() {
  if (!isActiveTimedState()) return;
  unsigned long now = millis();
  if (now - lastPeriodicStateSave < PERIODIC_STATE_SAVE_MS) return;
  lastPeriodicStateSave = now;
  saveState();
}

void saveState() {
  rtcState.magic            = STATE_MAGIC;
  rtcState.startState       = (int)startState;
  rtcState.stopState        = (int)stopState;
  rtcState.startAccelMs     = (uint32_t)startAccelMs;
  rtcState.engineRunning    = engineRunning;
  rtcState.stopRequested    = stopRequested;
  rtcState.emergencyStop    = emergencyStop;
  rtcState.currentAttempt   = currentAttempt;
  rtcState.stateElapsedMs   = (uint32_t)(millis() - stateStartTime);

  Preferences prefs;
  if (prefs.begin(NVS_NAMESPACE, false)) {
    prefs.putUInt("magic", STATE_MAGIC);
    prefs.putInt("startState", (int)startState);
    prefs.putInt("stopState", (int)stopState);
    prefs.putUInt("startAccelMs", (uint32_t)startAccelMs);
    prefs.putBool("engineRunning", engineRunning);
    prefs.putBool("stopRequested", stopRequested);
    prefs.putBool("emergencyStop", emergencyStop);
    prefs.putInt("currentAttempt", currentAttempt);
    prefs.putUInt("stateElapsedMs", rtcState.stateElapsedMs);
    prefs.end();
  }
  // [v2.6.0] Cada saveState() persiste startAccelMs, así que cualquier
  // ajuste de jog pendiente queda cubierto: limpiar el flag acá (un solo
  // punto) evita tener que hacerlo en cada sitio que llama saveState().
  startAccelDirty = false;
}

bool restoreState() {
  bool restored = false;
  bool fromRTC = false;
  bool fromNVS = false;

  if (rtcState.magic == STATE_MAGIC) {
    fromRTC = true;
    restored = true;
    Serial.println("[RTC] Datos validos encontrados en RTC memory.");
  } else {
    Preferences prefs;
    if (prefs.begin(NVS_NAMESPACE, true)) {
      uint32_t magic = prefs.getUInt("magic", 0);
      if (magic == STATE_MAGIC) {
        rtcState.startState       = prefs.getInt("startState", START_IDLE);
        rtcState.stopState        = prefs.getInt("stopState", STOP_IDLE);
        rtcState.startAccelMs     = prefs.getUInt("startAccelMs", 2000);
        rtcState.engineRunning    = prefs.getBool("engineRunning", false);
        rtcState.stopRequested    = prefs.getBool("stopRequested", false);
        rtcState.emergencyStop    = prefs.getBool("emergencyStop", false);
        rtcState.currentAttempt   = prefs.getInt("currentAttempt", 0);
        rtcState.stateElapsedMs   = prefs.getUInt("stateElapsedMs", 0);
        rtcState.magic            = STATE_MAGIC;
        fromNVS = true;
        restored = true;
        Serial.println("[NVS] Datos validos encontrados en NVS (corte de energia).");
      }
      prefs.end();
    }
  }

  if (!restored) {
    Serial.println("[BOOT] Sin datos persistentes. Arranque limpio.");
    return false;
  }

  // [v2.3.0] La lectura VIVA del hongo manda. Si llegamos aquí es porque en setup()
  // el hongo estaba liberado. No restauramos emergencia; solo la registramos.
  if (rtcState.emergencyStop) {
    Serial.println("[ESTOP] El sistema venia de un paro de emergencia (hongo ya liberado). Flag limpiado.");
  }
  emergencyStop = false;

  startState       = (StartState)rtcState.startState;
  stopState        = (StopState)rtcState.stopState;
  startAccelMs     = rtcState.startAccelMs;
  engineRunning    = rtcState.engineRunning;
  stopRequested    = rtcState.stopRequested;
  currentAttempt   = rtcState.currentAttempt;

  unsigned long now = millis();
  lastPeriodicStateSave = now;
  lastStartPress       = now;
  lastStopPress        = now;
  lastDisplayUpdate    = now;

  delay(200);
  calculateRPM();

  MotorSignal motorSig = readMotorSignal();

  if (stopRequested) {
    startState = START_IDLE;
    if (isMotorPhysicallyRunning(motorSig)) {
      engineRunning = true;
      if (stopState != STOP_MOVE_TO_IDLE && stopState != STOP_WAIT_ENGINE_OFF) {
        stopState = STOP_MOVE_TO_IDLE;
        stateStartTime = now;
      }
      Serial.printf("[RTC] Parada interrumpida. Reanudando stopState=%d (%.1fV, %.0f RPM).\n",
                    (int)stopState, lastVoltageReading, currentRPM);
      saveState();
    } else {
      Serial.println("[RTC] Parada completada durante reinicio. -> IDLE");
      stopRequested = false;
      startState    = START_IDLE;
      stopState     = STOP_IDLE;
      leaveMotorRunningMode();
      allOutputsOff();
      saveState();
    }
  } else if (engineRunning) {
    if (isMotorPhysicallyRunning(motorSig)) {
      enterMotorSuccess(now);
      Serial.printf("[RTC] Motor confirmado encendido (%.1fV, %.0f RPM). Estado restaurado.\n", lastVoltageReading, currentRPM);
      saveState();
    } else {
      Serial.println("[RTC] Motor no detectado tras reinicio. Estado reseteado a IDLE.");
      startState = START_IDLE;
      stopState  = STOP_IDLE;
      leaveMotorRunningMode();
      allOutputsOff();
      saveState();
    }
  } else if (isTransientStartState(startState)) {
    if (isMotorPhysicallyRunning(motorSig)) {
      enterMotorSuccess(now);
      Serial.printf("[RTC] Arranque interrumpido pero motor activo (%.1fV, %.0f RPM). -> SUCCESS (sin piñon).\n", lastVoltageReading, currentRPM);
      saveState();
    } else {
      Serial.printf("[RTC] Arranque interrumpido en fase %d. Reiniciando -> MOVE_TO_IDLE.\n", (int)startState);
      startState = START_MOVE_TO_IDLE;
      leaveMotorRunningMode();
      stateStartTime = now;
      cranking = false;
      saveState();
    }
  }

  if (stopRequested && (stopState == STOP_MOVE_TO_IDLE || stopState == STOP_WAIT_ENGINE_OFF)) {
    restoreStateStartTimeFromPersisted(now);
  } else if (startState == START_MOVE_TO_IDLE) {
    stateStartTime = now;
  }

  applyHardwareOutputs();
  lastVoltageReading = readBatteryVoltage();

  if (fromRTC) Serial.println("[RTC] Restauracion desde RTC memory completada.");
  else if (fromNVS) Serial.println("[NVS] Restauracion desde NVS flash completada.");
  return true;
}

void clearPersistentState() {
  rtcState.magic = 0;
  Preferences prefs;
  if (prefs.begin(NVS_NAMESPACE, false)) {
    prefs.clear();
    prefs.end();
  }
  Serial.println("[RTC/NVS] Estado persistente borrado.");
}

// ===== DECLARACIÓN ANTICIPADA =====
void requestStart();
void requestStop();

// ===== CALLBACKS LORAWAN =====
// NOTA: la librería Heltec entrega los downlinks por downLinkDataHandle().
// Estos callbacks On* solo se usan si tu versión de LoRaWan_APP los enlaza por nombre.
void OnJoinAccept( uint32_t netId ) {
  Serial.println("[LoRa] Join exitoso a la red.");
}
void OnDownlinkData( uint8_t *payload, uint16_t size, int16_t rssi, int8_t snr ) {
  if (size > 0 && size <= sizeof(rxBuffer)) {
    memcpy(rxBuffer, payload, size);
    rxCommandLen = size;
    Serial.printf("[LoRa] Downlink %d bytes: 0x%02X...\n", size, rxBuffer[0]);
  }
}
void OnTxData( void ) { Serial.println("[LoRa] Tx completada."); }

// ===== ISR: INTERRUPCIÓN RPM =====
void IRAM_ATTR countRpmPulse() {
  unsigned long nowUs = micros();
  portENTER_CRITICAL_ISR(&mux);
  // [v2.3.2 FIX] Primer flanco tras boot o tras reset por stale:
  // solo sembrar el timestamp. El "período" calculado contra 0 sería
  // enorme y contaminaría filteredPeriodUs con un RPM inicial artificialmente
  // bajo. Al retornar aquí, el siguiente flanco calculará un período real.
  if (lastPulseTimeUs == 0) {
    lastPulseTimeUs = nowUs;
    portEXIT_CRITICAL_ISR(&mux);
    return;
  }
  unsigned long period = nowUs - lastPulseTimeUs;
  if (period >= MIN_PULSE_INTERVAL_US) {
    lastPulsePeriodUs = period;
    newPulseAvailable = true;
    lastPulseTimeUs = nowUs;
  }
  portEXIT_CRITICAL_ISR(&mux);
}

// ===== LECTURA DE BATERÍA =====
float readBatteryVoltage() {
  int raw = analogRead(PIN_BATTERY);

  if (raw <= 0 || raw >= 4095) return handleInvalidVoltageReading();

  float voltajeEsp32   = (raw / 4095.0) * 3.3 * VOLTAGE_FACTOR;
  float rawVoltajeReal = (ADC_SLOPE * voltajeEsp32) + ADC_OFFSET;

  if (rawVoltajeReal < 4.0 || rawVoltajeReal > 22.0) return handleInvalidVoltageReading();

  // Lectura físicamente plausible: refrescar el timestamp de última validez.
  lastValidVoltageTime = millis();

  if (currentFilteredVoltage < 1.0) {
    currentFilteredVoltage = rawVoltajeReal;
    noiseStrikes = 0;
    return currentFilteredVoltage;
  }

  if (startState == START_SUCCESS) {
    if (fabsf(rawVoltajeReal - currentFilteredVoltage) > 2.5f) {
      noiseStrikes++;
      if (noiseStrikes < 10) return currentFilteredVoltage;
    } else { noiseStrikes = 0; }
  } else { noiseStrikes = 0; }

  float alpha = cranking ? VOLTAGE_EMA_ALPHA_CRANK : VOLTAGE_EMA_ALPHA;
  currentFilteredVoltage = (alpha * rawVoltajeReal) + ((1.0 - alpha) * currentFilteredVoltage);
  return currentFilteredVoltage;
}

// [FIX] Antes: las lecturas inválidas devolvían el valor cacheado para siempre,
// sin distinguir un glitch transitorio de una desconexión sostenida (sensor
// desenchufado, cable cortado, potenciómetro flotante). Ahora, igual que ya
// haces con el RPM (RPM_STALE_TIMEOUT_US), si lo inválido persiste más de
// VOLTAGE_STALE_TIMEOUT_MS, se asume desconexión real y se decae a 0 en vez
// de quedar congelado.
float handleInvalidVoltageReading() {
  if (millis() - lastValidVoltageTime > VOLTAGE_STALE_TIMEOUT_MS) {
    currentFilteredVoltage = 0.0;
  }
  return currentFilteredVoltage;
}

void resetVoltageFilter() {
  int raw = analogRead(PIN_BATTERY);
  if (raw <= 0 || raw >= 4095) return;
  float v = (ADC_SLOPE * ((raw / 4095.0) * 3.3 * VOLTAGE_FACTOR)) + ADC_OFFSET;
  if (v >= 6.0 && v <= 18.0) { currentFilteredVoltage = v; noiseStrikes = 0; }
}

// ===== FUNCIONES RPM =====
void calculateRPM() {
  portENTER_CRITICAL(&mux);
  bool hasNew            = newPulseAvailable;
  unsigned long periodUs = lastPulsePeriodUs;
  unsigned long lastEdgeUs = lastPulseTimeUs;
  newPulseAvailable = false;
  portEXIT_CRITICAL(&mux);

  if (hasNew && periodUs > 0) {
    float instRPM = (60000000.0f / (float)periodUs) / (float)MAGNETS_COUNT;
    if (instRPM > RPM_NOISE_CEILING) {
      // ruido: descartar
    } else {
      if (filteredPeriodUs < 1.0f) {
        filteredPeriodUs = (float)periodUs;
      } else {
        filteredPeriodUs = (RPM_PERIOD_EMA_ALPHA * (float)periodUs) + ((1.0f - RPM_PERIOD_EMA_ALPHA) * filteredPeriodUs);
      }
      currentRPM = (60000000.0f / filteredPeriodUs) / (float)MAGNETS_COUNT;
    }
  }

  unsigned long sinceLastEdgeUs = micros() - lastEdgeUs;
  if (lastEdgeUs > 0 && sinceLastEdgeUs > RPM_STALE_TIMEOUT_US) {
    currentRPM = 0.0f;
    filteredPeriodUs = 0.0f;
    // [v2.3.2 FIX] Resetear también lastPulseTimeUs para que el próximo
    // flanco (motor rearrancado) reciba el mismo tratamiento de "primer pulso":
    // solo siembra timestamp, sin contaminar el filtro con un período gigante.
    portENTER_CRITICAL(&mux);
    lastPulseTimeUs = 0;
    portEXIT_CRITICAL(&mux);
  }
}

// --- Capa única de lectura física (V + RPM) ---
MotorSignal readMotorSignal() {
  float v = readBatteryVoltage();
  lastVoltageReading = v;
  if (currentRPM > RPM_THRESHOLD) return MOTOR_RUNNING;
  if (v > VOLTAGE_THRESHOLD)     return MOTOR_RUNNING;
  if (v > VOLTAGE_START_MAX)     return MOTOR_CHARGING;
  return MOTOR_OFF;
}
bool isMotorPhysicallyRunning(MotorSignal sig) { return sig == MOTOR_RUNNING; }
bool isMotorPhysicallyRunning() { return isMotorPhysicallyRunning(readMotorSignal()); }
bool isMotorPhysicallyStopped(MotorSignal sig) { return sig == MOTOR_OFF; }
bool isMotorPhysicallyStopped() { return isMotorPhysicallyStopped(readMotorSignal()); }
bool canAttemptStart(MotorSignal sig) { return sig == MOTOR_OFF; }
// [v2.3.1] Eliminada la sobrecarga canAttemptStart() sin argumentos (no se usaba).

bool isMotorRunningMode() { return startState == START_SUCCESS; }

void enterMotorSuccess(unsigned long now) {
  cranking = false;
  digitalWrite(PIN_RELAY_START, LOW);
  engineRunning = true;
  startState = START_SUCCESS;
  stopState  = STOP_IDLE;
  stateStartTime = now;
}
void leaveMotorRunningMode() { engineRunning = false; }

// =====================================================
// [v2.3.0] SELECTOR MANUAL/REMOTO Y PARO DE EMERGENCIA
// =====================================================

// Lee el selector con un filtro de estabilidad (~150 ms).
void readControlMode() {
  static unsigned long lastCheck = 0;
  static ControlMode candidate  = CONTROL_MANUAL;
  static int stableCount        = 0;
  unsigned long now = millis();
  if (now - lastCheck < 50) return;
  lastCheck = now;

  ControlMode reading = (digitalRead(PIN_SELECTOR) == LOW) ? CONTROL_REMOTE : CONTROL_MANUAL;
  if (reading == candidate) {
    if (stableCount < 3) stableCount++;
    if (stableCount >= 3 && reading != controlMode) {
      controlMode = reading;
      Serial.printf("[MODO] Selector -> %s\n", controlMode == CONTROL_REMOTE ? "REMOTO" : "MANUAL");
    }
  } else {
    candidate = reading;
    stableCount = 0;
  }
}

// [v2.3.1 FIX] Rastrea si hubo un enclavamiento REAL antes de exigir la
// confirmación de liberación. Al bootear con el hongo liberado (latched=false),
// devuelve false de inmediato: ya no hay emergencia espuria de 100 ms al arranque.
bool readEstopLatched() {
  static bool latched            = false;   // estado confirmado de enclavamiento
  static unsigned long highSince = 0;

  if (digitalRead(PIN_ESTOP) == HIGH) {      // hongo enclavado
    latched   = true;
    highSince = 0;
    return true;
  }
  // Pin en HIGH:
  if (!latched) return false;               // nunca estuvo enclavado -> sin emergencia
  if (highSince == 0) highSince = millis();
  if (millis() - highSince >= 100) {        // 100 ms estable -> liberación confirmada
    latched = false;
    return false;
  }
  return true;                              // aún confirmando -> se mantiene por seguridad
}

void handleEmergencyStop() {
  bool latched = readEstopLatched();

  if (latched) {
    if (!emergencyStop) {
      emergencyStop = true;
      digitalWrite(PIN_RELAY_EXC, LOW);
      digitalWrite(PIN_RELAY_START, LOW);
      cranking = false;
      stopRequested       = false;
      jogPulseActive      = false; // aborta cualquier pulso de jog en curso
      leaveMotorRunningMode();
      startState     = START_IDLE;
      stopState      = STOP_IDLE;
      currentAttempt = 0;
      saveState();
      Serial.println("[ESTOP] PARO DE EMERGENCIA ACTIVADO. Llevando acelerador al minimo.");
    }

    // Llevar acelerador al MÍNIMO (única vía real de apagar el diésel).
    //if (!isAtMinPosition()) setAcel(HIGH, LOW);
    //else                    setAcel(LOW, LOW);

    // Redundancia: relés siempre en LOW mientras dure la emergencia
    digitalWrite(PIN_RELAY_EXC, LOW);
    digitalWrite(PIN_RELAY_START, LOW);

  } else {
    if (emergencyStop) {
      // [v2.3.2 FIX] No saltar a IDLE con el actuador congelado en posición
      // intermedia. Encolar una parada normal para reutilizar processStop(),
      // que ya sabe llevar al mínimo (setAcel HIGH,LOW hasta reachedMinPosition)
      // y esperar el apagado del motor con timeout. Si el operador vuelve a
      // enclavar durante esta secuencia, handleEmergencyStop() tomará prioridad
      // otra vez en el siguiente ciclo.
      emergencyStop = false;
      digitalWrite(PIN_RELAY_EXC, LOW);
      digitalWrite(PIN_RELAY_START, LOW);
      cranking = false;
      jogPulseActive = false; // aborta cualquier pulso de jog en curso
      // NO llamar setAcel(LOW,LOW) ni allOutputsOff(): processStop() debe
      // controlar el actuador desde aquí.
      stopRequested  = true;
      startState     = START_IDLE;
      stopState      = STOP_MOVE_TO_IDLE;
      stateStartTime = millis();
      currentAttempt = 0;
      leaveMotorRunningMode();
      saveState();
      Serial.println("[ESTOP] Paro liberado. Iniciando secuencia de parada segura.");
    }
  }
}

// ===== FUNCIONES OLED =====
void initDisplay() {
  pinMode(Vext, OUTPUT);
  digitalWrite(Vext, LOW);
  delay(100);
  display.init();
  display.setFont(ArialMT_Plain_10);
  display.setTextAlignment(TEXT_ALIGN_LEFT);
}
void displayBoot() {
  display.clear();
  display.setFont(ArialMT_Plain_16);
  display.setTextAlignment(TEXT_ALIGN_CENTER);
  display.drawString(64, 5,  "INGELTRON S.A.");
  display.setFont(ArialMT_Plain_10);
  display.drawString(64, 28, "Mech. Aireator");
  display.setTextAlignment(TEXT_ALIGN_RIGHT);
  display.drawString(128, 53, "v2.3 LoRa");
  display.display();
}
void displayBase(const char* statusStr, float voltage) {
  display.clear();
  display.setFont(ArialMT_Plain_10);
  display.setTextAlignment(TEXT_ALIGN_LEFT);
  display.drawString(0, 0, "INGELTRON");
  display.setTextAlignment(TEXT_ALIGN_RIGHT);
  display.drawString(128, 0, controlMode == CONTROL_REMOTE ? "[REMOTO]" : "[MANUAL]");
  display.drawHorizontalLine(0, 12, 128);
  display.setFont(ArialMT_Plain_16);
  display.setTextAlignment(TEXT_ALIGN_CENTER);
  display.drawString(64, 16, statusStr);
}
void displayIdle(float voltage) {
    displayBase("MOTOR OFF", voltage);
    char vBuf[16], rpmBuf[16];
    snprintf(vBuf, sizeof(vBuf), "%.1fV", voltage);
    snprintf(rpmBuf, sizeof(rpmBuf), "%d RPM", (int)currentRPM);
    display.setFont(ArialMT_Plain_10);
    display.drawString(64, 34, vBuf);
    display.drawString(64, 50, rpmBuf);
    display.display();
}
void displayRunning(float voltage) {
  displayBase("ENCENDIDO", voltage);
  char line1[32], line2[32];
  snprintf(line1, sizeof(line1), "%.1fV  %d RPM", voltage, (int)currentRPM);
  // [v2.6.0] Posición actual del acelerador (se ajusta en vivo con UP/DOWN).
  snprintf(line2, sizeof(line2), "Acel: %.2f s", startAccelMs / 1000.0);
  display.setFont(ArialMT_Plain_10);
  display.drawString(64, 34, line1); display.drawString(64, 50, line2);
  display.display();
}
void displayStarting(int attempt, float voltage) {
  displayBase("Iniciando...", voltage);
  char atmptBuf[32]; snprintf(atmptBuf, sizeof(atmptBuf), "Intento %d/%d", attempt + 1, MAX_ATTEMPTS);
  display.setFont(ArialMT_Plain_10); display.drawString(64, 38, atmptBuf);
  display.display();
}
void displayStopping(float voltage) {
  displayBase("APAGANDO...", voltage);
  char vBuf[16]; snprintf(vBuf, sizeof(vBuf), "%.1fV", voltage);
  display.setFont(ArialMT_Plain_10); display.drawString(64, 38, vBuf);
  display.display();
}
void displayStartFail(float voltage) {
  displayBase("!! FALLO !!", voltage);
  char buf[32]; snprintf(buf, sizeof(buf), "Sin arranque (%d int.)", MAX_ATTEMPTS);
  display.setFont(ArialMT_Plain_10); display.drawString(64, 34, buf);
  char vBuf[16]; snprintf(vBuf, sizeof(vBuf), "%.1fV", voltage);
  display.drawString(64, 50, vBuf); display.display();
}
void displayUnexpectedOff(float voltage) {
  displayBase("PARO INESPERADO", voltage);
  char buf[32]; snprintf(buf, sizeof(buf), "%.1fV  %d RPM", voltage, (int)currentRPM);
  display.setFont(ArialMT_Plain_10); display.drawString(64, 40, buf); display.display();
}
void displayMotorAlreadyOff(float voltage) {
  displayBase("YA APAGADO", voltage);
  char buf[32]; snprintf(buf, sizeof(buf), "Motor ya detenido");
  display.setFont(ArialMT_Plain_10); display.drawString(64, 34, buf);
  char vBuf[16]; snprintf(vBuf, sizeof(vBuf), "%.1fV", voltage);
  display.drawString(64, 50, vBuf); display.display();
}
void displayStateRestored(float voltage, bool motorOn) {
  displayBase(motorOn ? "ENCENDIDO" : "MOTOR OFF", voltage);
  char buf[32]; snprintf(buf, sizeof(buf), "Estado restaurado");
  display.setFont(ArialMT_Plain_10); display.drawString(64, 34, buf);
  char vBuf[16]; snprintf(vBuf, sizeof(vBuf), "%.1fV", voltage);
  display.drawString(64, 50, vBuf); display.display();
}
void displayEmergencyStop(float voltage) {
  display.clear();
  display.setFont(ArialMT_Plain_16);
  display.setTextAlignment(TEXT_ALIGN_CENTER);
  display.drawString(64, 6,  "PARO DE");
  display.drawString(64, 26, "EMERGENCIA");
  display.setFont(ArialMT_Plain_10);
  char buf[24]; snprintf(buf, sizeof(buf), "%.1fV  %d RPM", voltage, (int)currentRPM);
  display.drawString(64, 52, buf);
  display.display();
}
// ===== FUNCIONES AUXILIARES =====
void setAcel(int in1, int in2) {
  digitalWrite(PIN_ACCEL_IN1, in1); digitalWrite(PIN_ACCEL_IN2, in2);
}
bool isAtMinPosition() { return (digitalRead(PIN_LIMIT_SW_MIN) == HIGH); }
bool reachedMinPosition(unsigned long elapsed) {
  if (digitalRead(PIN_LIMIT_SW_MIN) == HIGH) return true;
  if (elapsed >= TIME_TO_IDLE) return true;
  return false;
}
void allOutputsOff() {
  digitalWrite(PIN_RELAY_START, LOW);
  digitalWrite(PIN_RELAY_EXC, LOW);
  setAcel(LOW, LOW);
  cranking = false;
}

void applyHardwareOutputs() {
  cranking = false;

  if (stopRequested) {
    digitalWrite(PIN_RELAY_START, LOW);
    digitalWrite(PIN_RELAY_EXC, LOW);
    // STOP_MOVE_TO_IDLE -> desacelerar hacia el mínimo (LOW,HIGH); si no, apagar salida.
    setAcel(LOW, stopState == STOP_MOVE_TO_IDLE ? HIGH : LOW);
    return;
  }
  if (isMotorRunningMode()) {
    digitalWrite(PIN_RELAY_EXC, HIGH);
    digitalWrite(PIN_RELAY_START, LOW);
    setAcel(LOW, LOW);
    return;
  }
  if (startState == START_MOVE_TO_IDLE) {
    digitalWrite(PIN_RELAY_START, LOW);
    digitalWrite(PIN_RELAY_EXC, LOW);
    setAcel(LOW, HIGH); // desacelerar hacia el mínimo
    return;
  }
  digitalWrite(PIN_RELAY_START, LOW);
  digitalWrite(PIN_RELAY_EXC, LOW);
  setAcel(LOW, LOW);
}

// ===== INICIAR STOP =====
void requestStop() {
  if (startState == START_IDLE && isMotorPhysicallyStopped()) {
    showMotorAlreadyOff = true;
    motorAlreadyOffTimer = millis();
    Serial.println("[STOP] Motor ya esta apagado. Ignorando comando.");
    return;
  }
  stopRequested  = true;
  digitalWrite(PIN_RELAY_START, LOW); digitalWrite(PIN_RELAY_EXC, LOW);
  startState = START_IDLE; currentAttempt = 0;
  jogPulseActive = false; // aborta cualquier pulso de jog en curso
  stopState = STOP_MOVE_TO_IDLE; stateStartTime = millis();
  resetVoltageFilter();
  saveState();
  Serial.println("STOP solicitado. Seguridad activada.");
}

// ===== INICIAR START =====
void requestStart() {
  MotorSignal sig = readMotorSignal();
  if (!canAttemptStart(sig)) {
    if (sig == MOTOR_CHARGING) {
      Serial.printf("[START] BLOQUEADO: Voltaje %.1fV > %.1fV. Alternador cargando.\n", lastVoltageReading, VOLTAGE_START_MAX);
    } else {
      Serial.printf("[START] BLOQUEADO: Motor ya activo (%.1fV, %.0f RPM).\n", lastVoltageReading, currentRPM);
    }
    return;
  }
  stopRequested = false;
  leaveMotorRunningMode();
  currentAttempt = 0; stopState = STOP_IDLE; startState = START_MOVE_TO_IDLE;
  stateStartTime = millis(); setAcel(LOW, LOW);
  jogPulseActive = false; // aborta cualquier pulso de jog en curso
  saveState();
  Serial.println("START iniciado.");
}

// ===== PROCESOS DE MOTOR =====
void processStart() {
  if (stopRequested) return;
  unsigned long now = millis(); unsigned long elapsed = now - stateStartTime;
  StartState prevState = startState;
  switch (startState) {
    case START_IDLE: break;
    case START_MOVE_TO_IDLE:
      if (reachedMinPosition(elapsed)) { setAcel(LOW, LOW); startState = START_MOVE_TO_STARTPOS; stateStartTime = now; } 
      else { setAcel(LOW, HIGH); } break;
    case START_MOVE_TO_STARTPOS:
      setAcel(HIGH, LOW);
      if (elapsed >= startAccelMs) { setAcel(LOW, LOW); digitalWrite(PIN_RELAY_EXC, HIGH); startState = START_EXC_ON; stateStartTime = now; } break;
    case START_EXC_ON:
      if (elapsed >= 1000) { digitalWrite(PIN_RELAY_START, HIGH); cranking = true; startState = START_CRANK_ON; stateStartTime = now; } break;
    case START_CRANK_ON: {
      MotorSignal sig = readMotorSignal();
      if (isMotorPhysicallyRunning(sig)) { enterMotorSuccess(now); break; }
      if (elapsed >= (unsigned long)START_TIME) { cranking = false; digitalWrite(PIN_RELAY_START, LOW); startState = START_CRANK_WAIT; stateStartTime = now; } break;
    }
    case START_CRANK_WAIT:
      if (elapsed >= 2000) {
        MotorSignal sig = readMotorSignal();
        if (isMotorPhysicallyRunning(sig)) { enterMotorSuccess(now); } 
        else {
          currentAttempt++;
          if (currentAttempt >= MAX_ATTEMPTS) { cranking = false; digitalWrite(PIN_RELAY_EXC, LOW); startState = START_FAIL; stateStartTime = millis(); }
          else { resetVoltageFilter(); startState = START_WAIT_BETWEEN; stateStartTime = now; }
        }
      } break;
    case START_WAIT_BETWEEN: {
      MotorSignal sig = readMotorSignal();
      if (isMotorPhysicallyRunning(sig)) { enterMotorSuccess(now); break; }
      if (elapsed >= (unsigned long)WAIT_BETWEEN) { cranking = true; digitalWrite(PIN_RELAY_START, HIGH); startState = START_CRANK_ON; stateStartTime = now; } break;
    }
    case START_SUCCESS:
      if (isMotorPhysicallyStopped()) {
        leaveMotorRunningMode();
        allOutputsOff();
        startState = START_UNEXPECTED_OFF;
        saveState();
      }
      break;
    case START_FAIL: {
      unsigned long elapsedFail = now - stateStartTime;
      if (!reachedMinPosition(elapsedFail)) setAcel(LOW, HIGH); // desacelerar hasta el mínimo
      else setAcel(LOW, LOW);
      break;
    }
    case START_UNEXPECTED_OFF: break;
  }
  if (startState != prevState) saveState();
}

void processStop() {
  if (!stopRequested) return;
  unsigned long now = millis(); unsigned long elapsed = now - stateStartTime;
  StopState prevState = stopState;
  switch (stopState) {
    case STOP_IDLE: break;
    case STOP_MOVE_TO_IDLE:
      setAcel(LOW, HIGH);
      if (reachedMinPosition(elapsed)) { setAcel(LOW, LOW); stopState = STOP_WAIT_ENGINE_OFF; stateStartTime = now; } break;
    case STOP_WAIT_ENGINE_OFF:
      // Filtro CLAVE: en un diésel la única forma real de saber que se apagó es
      // que el acelerador esté al MÍNIMO. Voltaje y RPM (dentro de
      // isMotorPhysicallyStopped) son solo confirmación extra.
      if (!isAtMinPosition()) {
        // Aún no llegó al mínimo: seguir desacelerando y NO declarar apagado.
        setAcel(LOW, HIGH);
        break;
      }
      setAcel(LOW, LOW); // mínimo confirmado -> soltar actuador
      // Solo con el acelerador al mínimo confirmamos apagado por V+RPM.
      // El timeout de 15s es respaldo, y solo aplica ya estando en el mínimo.
      if (isMotorPhysicallyStopped() || elapsed >= 15000) {
        digitalWrite(PIN_RELAY_EXC, LOW);
        leaveMotorRunningMode();
        stopRequested = false; startState = START_IDLE; stopState = STOP_IDLE; currentRPM = 0.0; filteredPeriodUs = 0.0f;
      } break;
  }
  if (stopState != prevState) saveState();
}

// [v2.6.0] Jog de posición: un pulso fijo PULSE_MS mueve el actuador Y muta
// startAccelMs en la misma cantidad (+= sube/acelera, -= baja/desacelera).
// Local (botones) y remoto (downlink 0x03/0x04) llaman esta MISMA función,
// para que el efecto sea idéntico sin importar el origen. No bloquea loop():
// el pulso se cierra de forma asíncrona en handleJogPulse().
void startJog(int direction) {
  if (jogPulseActive) return; // pulso en curso: ignora solicitudes superpuestas

  if (direction > 0) setAcel(HIGH, LOW); // sube/acelera (misma dirección que START_MOVE_TO_STARTPOS)
  else                setAcel(LOW, HIGH); // baja/desacelera
  jogPulseActive = true;
  jogPulseStart  = millis();

  long ms = (long)startAccelMs + (long)direction * (long)PULSE_MS;
  if (ms < (long)START_ACCEL_MIN) ms = (long)START_ACCEL_MIN;
  if (ms > (long)START_ACCEL_MAX) ms = (long)START_ACCEL_MAX;
  startAccelMs    = (unsigned long)ms;
  startAccelDirty = true;

  Serial.printf("[JOG] %s -> startAccelMs=%lu ms\n", direction > 0 ? "SUBE" : "BAJA", startAccelMs);
}

// Cierre no bloqueante del pulso de jog: se llama en cada vuelta de loop().
void handleJogPulse() {
  if (jogPulseActive && millis() - jogPulseStart >= PULSE_MS) {
    setAcel(LOW, LOW);
    jogPulseActive = false;
  }
}

// Botones físicos UP/DOWN: jog directo, solo con el motor CORRIENDO (es la
// única forma de juzgar si la posición quedó bien) y en modo MANUAL. Ya no
// existe el combo "ambos botones" ni una pantalla de edición aparte.
void handleSpeedJogButtons() {
  if (controlMode != CONTROL_MANUAL) { prevBtnUp = false; prevBtnDown = false; return; }

  bool btnUp = (digitalRead(PIN_BTN_UP) == HIGH); bool btnDown = (digitalRead(PIN_BTN_DOWN) == HIGH);
  if (isMotorRunningMode() && !stopRequested) {
    if (btnUp && !prevBtnUp)     startJog(+1);
    else if (btnDown && !prevBtnDown) startJog(-1);
  }
  prevBtnUp = btnUp; prevBtnDown = btnDown;
}

// =====================================================
// TELEMETRÍA Y CONTROL LORAWAN
// =====================================================
void downLinkDataHandle(McpsIndication_t *mcpsIndication) {
  Serial.printf("[LoRa] Downlink puerto %d, %d bytes\n", mcpsIndication->Port, mcpsIndication->BufferSize);
  if (mcpsIndication->BufferSize > 0 && mcpsIndication->BufferSize <= sizeof(rxBuffer)) {
    memcpy(rxBuffer, mcpsIndication->Buffer, mcpsIndication->BufferSize);
    rxCommandLen = mcpsIndication->BufferSize;
  }
}
// [EDITADO] Byte 0 del uplink: estado del motor.
//   0=apagado · 1=encendido · 2=arrancando · 3=apagando · 4=falla de arranque
//   5=emergencia · 6=paro inesperado (NUEVO v2.4.1)
//
// [v2.4.1] Se separó el antiguo código 4 (que agrupaba dos causas distintas)
// en dos códigos independientes, para que la app pueda distinguir sin
// ambigüedad qué pasó, sin depender de un decoder de ChirpStack:
//   4 = START_FAIL           -> el motor NUNCA llegó a arrancar (agotó los
//                               3 intentos de crank). Revisar sistema de arranque.
//   6 = START_UNEXPECTED_OFF -> el motor SÍ había arrancado (llegó a
//                               START_SUCCESS) y se detuvo solo. Revisar
//                               combustible o falla mecánica.
// CAMBIO ADITIVO Y NO DISRUPTIVO: el byte 0 sigue en la misma posición del
// payload, con el mismo tamaño (7 bytes totales, sin cambios). Los códigos
// 0,1,2,3,5 mantienen exactamente el mismo significado y valor de antes;
// solo se agrega el código 6 como un valor nuevo. Cualquier backend que ya
// interprete 0/1/2/3/5 sigue funcionando igual; solo necesita agregar el
// manejo del valor 6 (antes ese caso llegaba como 4, indistinguible del
// fallo de arranque).
uint8_t buildStateByte() {
  if (emergencyStop) return 5;
  if (stopRequested) return 3;
  if (isMotorRunningMode()) return 1;
  if (startState == START_UNEXPECTED_OFF) return 6;   // motor ya había arrancado y se apagó solo
  if (startState == START_FAIL) return 4;              // nunca llegó a arrancar
  if (startState != START_IDLE && startState != START_SUCCESS) return 2;
  return 0;
}

// [EDITADO] Byte 6 del uplink (NUEVO): flags que consume la app.
//   bit0 = selector (1=REMOTO, 0=MANUAL)  -> habilita el control desde la app
//   bit1 = emergencia
//   bit2 = motor corriendo
uint8_t buildFlagsByte() {
  uint8_t f = 0;
  if (controlMode == CONTROL_REMOTE) f |= 0x01;
  if (emergencyStop)                 f |= 0x02;
  if (isMotorRunningMode())          f |= 0x04;
  return f;
}

void processLoRaWAN() {
  if (!IOT_ENABLED) return;

  // [EDITADO] Uplink inmediato ante un cambio de estado/selector/emergencia.
  // Sin esto la app tardaría hasta 60 s en enterarse (y en confirmar una orden ON/OFF).
  // Se respeta un mínimo entre envíos forzados para no saturar el enlace.
  if (deviceState == DEVICE_STATE_SLEEP) {
    uint8_t st = buildStateByte();
    uint8_t fl = buildFlagsByte();
    if ((st != lastTxState || fl != lastTxFlags) &&
        (millis() - lastForcedTx >= MIN_FORCED_TX_INTERVAL)) {
      Serial.println("[LoRa] Cambio de estado -> uplink inmediato.");
      deviceState = DEVICE_STATE_SEND;
    }
  }

  switch( deviceState ) {
    case DEVICE_STATE_INIT: LoRaWAN.init(loraWanClass, loraWanRegion); deviceState = DEVICE_STATE_JOIN; break;
    case DEVICE_STATE_JOIN: LoRaWAN.join(); break;
    case DEVICE_STATE_SEND: {
      // [EDITADO] Uplink de 7 bytes: byte de flags con el SELECTOR,
      // que la app necesita para habilitar el control remoto.
      appDataSize = 7;
      appData[0] = buildStateByte();
      float v = readBatteryVoltage();
      appData[1] = (uint8_t)constrain(v * 10.0, 0, 255);
      uint16_t rpmInt = (uint16_t)currentRPM;
      appData[2] = highByte(rpmInt); appData[3] = lowByte(rpmInt);
      // [v2.5.0] Bytes 4-5: tiempo de aceleración inicial configurable (ms),
      // antes ocupados por el targetRPM del control automático (eliminado).
      uint16_t accelInt = (uint16_t)startAccelMs;
      appData[4] = highByte(accelInt); appData[5] = lowByte(accelInt);
      // [EDITADO] Byte 6: flags (selector / emergencia / motor corriendo).
      appData[6] = buildFlagsByte();
      // [EDITADO] Registrar lo enviado para el uplink on-change.
      lastTxState = appData[0];
      lastTxFlags = appData[6];
      lastForcedTx = millis();
      LoRaWAN.send(); deviceState = DEVICE_STATE_CYCLE; break;
    }
    case DEVICE_STATE_CYCLE: txDutyCycleTime = appTxDutyCycle + randr(0, APP_TX_DUTYCYCLE_RND); LoRaWAN.cycle(txDutyCycleTime); deviceState = DEVICE_STATE_SLEEP; break;
    case DEVICE_STATE_SLEEP: LoRaWAN.sleep(loraWanClass); break;
    default: deviceState = DEVICE_STATE_INIT; break;
  }
  if (rxCommandLen > 0) {
    uint8_t cmd = rxBuffer[0];
    // [v2.3.1 FIX] Nunca ejecutar comandos remotos durante una emergencia activa.
    if (emergencyStop) { rxCommandLen = 0; return; }
    // [v2.3.0] Comandos remotos SOLO se ejecutan en modo REMOTO.
    if (controlMode != CONTROL_REMOTE) {
      Serial.printf("[LoRa] Comando 0x%02X IGNORADO: selector en modo MANUAL.\n", cmd);
      rxCommandLen = 0;
      return;
    }
    Serial.printf("[LoRa] Ejecutando: 0x%02X (%d bytes)\n", cmd, rxCommandLen);
    switch (cmd) {
      // [EDITADO] FIX: los comandos remotos eran MÁS restrictivos que los
      // botones físicos. Con startState == START_FAIL (o START_UNEXPECTED_OFF) el nodo
      // quedaba BLOQUEADO para el control remoto: 0x01 exigía IDLE y 0x02 exigía motor
      // en marcha, así que ninguno hacía nada y solo se recuperaba con el botón físico.
      // Ahora replican exactamente la lógica de PIN_BTN_START / PIN_BTN_STOP.
      case 0x01:
        if (!isMotorRunningMode() && !stopRequested &&
            (startState == START_IDLE || startState == START_FAIL ||
             startState == START_UNEXPECTED_OFF)) {
          requestStart();
        } else {
          Serial.println("[LoRa] 0x01 ignorado: el motor ya corre o hay una parada en curso.");
        }
        break;
      case 0x02:
        // requestStop() ya se auto-protege: si está en IDLE y físicamente apagado,
        // muestra "YA APAGADO" y no hace nada.
        if (!stopRequested) requestStop();
        else Serial.println("[LoRa] 0x02 ignorado: ya hay una parada en curso.");
        break;
      // [v2.6.0] Jog remoto: mismo efecto que los botones físicos UP/DOWN.
      // Solo tiene sentido con el motor corriendo (es como se juzga si la
      // posición quedó bien) — misma restricción que en local.
      case 0x03:
        if (isMotorRunningMode() && !stopRequested) startJog(+1);
        else Serial.println("[LoRa] 0x03 ignorado: el motor no esta corriendo.");
        break;
      case 0x04:
        if (isMotorRunningMode() && !stopRequested) startJog(-1);
        else Serial.println("[LoRa] 0x04 ignorado: el motor no esta corriendo.");
        break;
      // [v2.6.0] Fija startAccelMs de forma ABSOLUTA. Ya NO es la forma normal
      // de ajustar la posición (eso se aprende con el jog, 0x03/0x04): la app
      // solo usa este comando para restablecer al default de fábrica (2000 ms).
      // Payload [0x05, MSB, LSB], big-endian. Rango 500-6625 ms.
      // Ej: {0x05, 0x07, 0xD0} = 2000 ms = 2.0 s.
      case 0x05: {
        if (rxCommandLen < 3) {
          Serial.println("[LoRa] 0x05 rechazado: payload debe ser 3 bytes.");
          break;
        }
        uint16_t newAccelMs = ((uint16_t)rxBuffer[1] << 8) | (uint16_t)rxBuffer[2];
        if (newAccelMs < (uint16_t)START_ACCEL_MIN || newAccelMs > (uint16_t)START_ACCEL_MAX) {
          Serial.printf("[LoRa] 0x05 rechazado: %u fuera de rango [%lu, %lu].\n",
                        newAccelMs, START_ACCEL_MIN, START_ACCEL_MAX);
          break;
        }
        startAccelMs = (unsigned long)newAccelMs;
        saveState();
        Serial.printf("[LoRa] Aceleracion inicial (absoluta) -> %u ms\n", newAccelMs);
        break;
      }
    }
    rxCommandLen = 0;
  }
}

// ===== SETUP =====
void setup() {
  Serial.begin(115200);

  // [EDITADO] FIX CRÍTICO: inicialización del MCU y del radio SX1262.
  // Sin esto el SPI del radio nunca arranca -> la librería imprime "spi timeout"
  // en bucle y luego panic. No se notaba antes porque IOT_ENABLED era false y
  // processLoRaWAN() retornaba de inmediato.
  // NOTA: esta versión del board package de Heltec usa Mcu.begin() sin argumentos.
  // (En versiones más nuevas es: Mcu.begin(HELTEC_BOARD, SLOW_CLK_TPYE);)
  Mcu.begin();
  deviceState = DEVICE_STATE_INIT;

  pinMode(PIN_BTN_START, INPUT_PULLDOWN); pinMode(PIN_BTN_STOP, INPUT_PULLDOWN);
  pinMode(PIN_RELAY_EXC, OUTPUT); pinMode(PIN_RELAY_START, OUTPUT);
  pinMode(PIN_ACCEL_IN1, OUTPUT); pinMode(PIN_ACCEL_IN2, OUTPUT);
  pinMode(PIN_BTN_UP, INPUT_PULLDOWN); pinMode(PIN_BTN_DOWN, INPUT_PULLDOWN);
  pinMode(PIN_LIMIT_SW_MIN, INPUT); pinMode(PIN_RPM, INPUT);
  // [v2.3.2] PIN_SELECTOR pasa a INPUT: el SPDT externo (común a GPIO,
  // posiciones a 3V3 y GND) ya fija ambos niveles activamente; el pull-up
  // interno solo pelearía contra el brazo a GND desperdiciando corriente.
  // PIN_ESTOP mantiene INPUT_PULLUP: el NO cierra a GND al enclavarse y el
  // pull-up interno provee el HIGH en reposo.
  pinMode(PIN_SELECTOR, INPUT);
  pinMode(PIN_ESTOP, INPUT);
  attachInterrupt(digitalPinToInterrupt(PIN_RPM), countRpmPulse, RISING);
  analogSetAttenuation(ADC_11db); 
  initDisplay(); displayBoot();

  delay(2000);

  delay(20);
  controlMode = (digitalRead(PIN_SELECTOR) == LOW) ? CONTROL_REMOTE : CONTROL_MANUAL;
  Serial.printf("[MODO] Arranque en %s\n", controlMode == CONTROL_REMOTE ? "REMOTO" : "MANUAL");

  // [v2.3.0] Chequeo FÍSICO EN VIVO del paro antes de restaurar nada.
  if (digitalRead(PIN_ESTOP) == HIGH) {
    emergencyStop = true;
    allOutputsOff();
    digitalWrite(PIN_RELAY_EXC, LOW);
    digitalWrite(PIN_RELAY_START, LOW);
    startState = START_IDLE; stopState = STOP_IDLE;
    stopRequested = false; leaveMotorRunningMode();
    jogPulseActive = false;
    currentAttempt = 0;
    saveState();
    displayEmergencyStop(readBatteryVoltage());
    Serial.println("[ESTOP] Arranque con hongo ENCLAVADO. Motor NO restaurado. -> loop().");
    return;
  }

  // Protección anti-brownout cíclico
  rtcState.bootCount++;
  unsigned long now = millis();
  if (now - rtcState.lastBootMs > 10000) rtcState.bootCount = 1;
  rtcState.lastBootMs = now;

  if (rtcState.bootCount > 3) {
    Serial.println("[BOOT] Demasiados reinicios seguidos. Forzando IDLE seguro.");
    clearPersistentState();
    allOutputsOff();
    startState = START_IDLE; 
    stopState = STOP_IDLE; 
    leaveMotorRunningMode();
    stopRequested = false;
    jogPulseActive = false;
    currentAttempt = 0;
  } else {
    bool restored = restoreState();
    if (restored) {
      displayStateRestored(lastVoltageReading, isMotorRunningMode());
      unsigned long restoredDisplayStart = millis();
      while (millis() - restoredDisplayStart < 1500) {
        calculateRPM();
        delay(10);
      }
    }
  }

  if (startState == START_IDLE && !isMotorRunningMode()) {
    if (isMotorPhysicallyRunning()) {
      digitalWrite(PIN_RELAY_EXC, HIGH);
      setAcel(LOW, LOW);
      enterMotorSuccess(millis());
      saveState();
    } else {
      allOutputsOff();
      startState = START_IDLE;
      stopState = STOP_IDLE;
      leaveMotorRunningMode();
    }
  }

  Serial.println("Sistema listo.");
}

// ===== LOOP =====
void loop() {
  unsigned long now = millis();

  // === PRIORIDAD ABSOLUTA: PARO DE EMERGENCIA ===
  handleEmergencyStop();
  if (emergencyStop) {
    calculateRPM();
    if (now - lastDisplayUpdate >= DISPLAY_INTERVAL) {
      displayEmergencyStop(readBatteryVoltage());
      lastDisplayUpdate = now;
    }
    processLoRaWAN();
    delay(1);
    return;
  }

  readControlMode();

  // STOP físico: SIEMPRE activo (anulación local de seguridad)
  bool btnStop = (digitalRead(PIN_BTN_STOP) == HIGH);
  if (btnStop && !prevBtnStop && (now - lastStopPress > debounceDelay) && !stopRequested) {
    lastStopPress = now; requestStop();
  }
  prevBtnStop = btnStop;

  // START físico: SOLO en modo MANUAL
  bool btnStart = (digitalRead(PIN_BTN_START) == HIGH);
  if (controlMode == CONTROL_MANUAL) {
    if (btnStart && !prevBtnStart && !stopRequested
        && (startState == START_IDLE || startState == START_FAIL || startState == START_UNEXPECTED_OFF)
        && (now - lastStartPress > debounceDelay)) {
      lastStartPress = now; requestStart();
    }
  }
  prevBtnStart = btnStart;

  processStart(); processStop();
  periodicStateSaveIfNeeded();
  calculateRPM();
  handleSpeedJogButtons();
  handleJogPulse();

  if (now - lastDisplayUpdate >= DISPLAY_INTERVAL) {
    float v = (startState == START_CRANK_ON || startState == START_WAIT_BETWEEN) ? lastVoltageReading : readBatteryVoltage();
    if (showMotorAlreadyOff && (now - motorAlreadyOffTimer < MOTOR_ALREADY_OFF_DURATION)) {
      displayMotorAlreadyOff(v);
    } else if (stopRequested) displayStopping(v);
    else if (startState == START_FAIL) displayStartFail(v);
    else if (startState == START_UNEXPECTED_OFF) displayUnexpectedOff(v);
    else if (startState != START_IDLE && startState != START_SUCCESS) displayStarting(currentAttempt, v);
    else if (isMotorRunningMode()) displayRunning(v);
    else displayIdle(v);
    if (showMotorAlreadyOff && (now - motorAlreadyOffTimer >= MOTOR_ALREADY_OFF_DURATION)) showMotorAlreadyOff = false;
    lastDisplayUpdate = now;
  }
  processLoRaWAN();
  delay(1);
}
