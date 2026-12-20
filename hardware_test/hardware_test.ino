#include <Arduino.h>

// ESP32-C3 Super Mini + DRV8833, parallel H-bridges.
// GPIO4 -> IN1 + IN3; GPIO5 -> IN2 + IN4.
// OUT1 + OUT3 = yellow L1; OUT2 + OUT4 = green L2.
// Test only two antiparallel LEDs with a shared 330-ohm resistor.
constexpr uint8_t PIN_IN13 = 4;
constexpr uint8_t PIN_IN24 = 5;
constexpr uint32_t DEAD_US = 50;
constexpr uint32_t HALF_PERIOD_US = 1000;  // 500 Hz full cycle

enum class Drive : uint8_t { Off, Forward, Reverse };
enum class Mode : uint8_t { Auto, Off, Forward, Reverse, Slow, Both };

struct Step { Mode mode; uint32_t durationMs; };
constexpr Step steps[] = {
  {Mode::Off, 1000},
  {Mode::Forward, 2000},
  {Mode::Reverse, 2000},
  {Mode::Slow, 4000},
  {Mode::Both, 5000},
  {Mode::Off, 1000}
};
constexpr size_t STEP_COUNT = sizeof(steps) / sizeof(steps[0]);

Drive currentDrive = Drive::Off;
Mode selectedMode = Mode::Auto;
Mode activeMode = Mode::Off;
uint32_t modeStartMs = 0;
uint32_t modeStartUs = 0;
uint32_t autoStepStartMs = 0;
size_t autoIndex = 0;

// Explicit prototypes keep Arduino's sketch preprocessor from inserting
// declarations ahead of the enum definitions.
const char* modeName(Mode m);
void drive(Drive next);
void beginActiveMode(Mode m);
void chooseMode(Mode m);
void printHelp();
void readCommands();
void updateAuto();
void updateOutput();

const char* modeName(Mode m) {
  switch (m) {
    case Mode::Auto: return "AUTO";
    case Mode::Off: return "OFF";
    case Mode::Forward: return "A: L1+ / L2-";
    case Mode::Reverse: return "B: L1- / L2+";
    case Mode::Slow: return "Alternating 500 ms";
    case Mode::Both: return "Both: 500 Hz polarity alternation";
  }
  return "Unknown";
}

// Break before make: never command both logic inputs HIGH.
// 00 = high-impedance outputs. It is also our OFF state.
void drive(Drive next) {
  if (next == currentDrive) return;
  digitalWrite(PIN_IN13, LOW);
  digitalWrite(PIN_IN24, LOW);
  if (next != Drive::Off) {
    delayMicroseconds(DEAD_US);
    if (next == Drive::Forward) digitalWrite(PIN_IN13, HIGH);
    else digitalWrite(PIN_IN24, HIGH);
  }
  currentDrive = next;
}

void beginActiveMode(Mode m) {
  drive(Drive::Off);
  activeMode = m;
  modeStartMs = millis();
  modeStartUs = micros();
  Serial.print("Mode: ");
  Serial.println(modeName(m));
}

void chooseMode(Mode m) {
  selectedMode = m;
  if (m == Mode::Auto) {
    autoIndex = 0;
    autoStepStartMs = millis();
    Serial.println("Automatic sequence started.");
    beginActiveMode(steps[0].mode);
  } else {
    beginActiveMode(m);
  }
}

void printHelp() {
  Serial.println("\nSylmazg Light - USB hardware test");
  Serial.println("GPIO4 -> IN1+IN3 | GPIO5 -> IN2+IN4");
  Serial.println("0 = OFF");
  Serial.println("1 = First polarity (yellow L1 positive)");
  Serial.println("2 = Reverse polarity (green L2 positive)");
  Serial.println("3 = Slow alternation (500 ms per polarity)");
  Serial.println("4 = Both LEDs appear lit (500 Hz full cycle)");
  Serial.println("a = Automatic sequence");
  Serial.println("? = Help / current mode");
  Serial.print("Current mode: ");
  Serial.println(modeName(activeMode));
}

void readCommands() {
  // Limit work per loop so multiple characters cannot stall alternating output.
  for (uint8_t i = 0; i < 16 && Serial.available() > 0; ++i) {
    char c = static_cast<char>(Serial.read());
    switch (c) {
      case '0': chooseMode(Mode::Off); break;
      case '1': chooseMode(Mode::Forward); break;
      case '2': chooseMode(Mode::Reverse); break;
      case '3': chooseMode(Mode::Slow); break;
      case '4': chooseMode(Mode::Both); break;
      case 'a': case 'A': chooseMode(Mode::Auto); break;
      case '?': case 'h': case 'H': printHelp(); break;
      case '\r': case '\n': case ' ': case '\t': break;
      default: Serial.println("Unknown command. Type ? for help."); break;
    }
  }
}

void updateAuto() {
  if (selectedMode != Mode::Auto) return;
  const uint32_t now = millis();
  if (static_cast<uint32_t>(now - autoStepStartMs) >= steps[autoIndex].durationMs) {
    autoIndex = (autoIndex + 1) % STEP_COUNT;
    autoStepStartMs = now;
    beginActiveMode(steps[autoIndex].mode);
  }
}

void updateOutput() {
  switch (activeMode) {
    case Mode::Off: drive(Drive::Off); break;
    case Mode::Forward: drive(Drive::Forward); break;
    case Mode::Reverse: drive(Drive::Reverse); break;
    case Mode::Slow:
      drive(((static_cast<uint32_t>(millis() - modeStartMs) / 500U) % 2U) == 0U
            ? Drive::Forward : Drive::Reverse);
      break;
    case Mode::Both:
      drive(((static_cast<uint32_t>(micros() - modeStartUs) / HALF_PERIOD_US) % 2U) == 0U
            ? Drive::Forward : Drive::Reverse);
      break;
    default: drive(Drive::Off); break;
  }
}

void setup() {
  pinMode(PIN_IN13, OUTPUT);
  digitalWrite(PIN_IN13, LOW);
  pinMode(PIN_IN24, OUTPUT);
  digitalWrite(PIN_IN24, LOW);
  currentDrive = Drive::Off;
  Serial.begin(115200);
  chooseMode(Mode::Auto);
  printHelp();
}

void loop() {
  readCommands();
  updateAuto();
  updateOutput();
  // Keep the scheduler healthy while preserving sub-millisecond timing.
  delayMicroseconds(50);
  static uint32_t lastYieldMs = 0;
  if (static_cast<uint32_t>(millis() - lastYieldMs) >= 10U) {
    lastYieldMs = millis();
    delay(1);
  }
}
