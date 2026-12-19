#include <Keypad.h>
#include <LiquidCrystal.h>
#include <math.h>

// Parallel 16x2 LCD: LiquidCrystal(rs, enable, d4, d5, d6, d7)
LiquidCrystal lcd(10, 11, 12, 13, A0, A1);

const byte ROWS = 4;
const byte COLS = 4;

char keys[ROWS][COLS] = {
  {'1', '2', '3', 'A'},
  {'4', '5', '6', 'B'},
  {'7', '8', '9', 'C'},
  {'*', '0', '#', 'D'}
};

// Update these if your final keypad wiring differs from D2-D9
byte rowPins[ROWS] = {2, 3, 4, 5}; // Row 1..4
byte colPins[COLS] = {6, 7, 8, 9}; // Col 1..4

Keypad keypad = Keypad(makeKeymap(keys), rowPins, colPins, ROWS, COLS);

const unsigned long DOUBLE_TAP_MS = 400;

double operandA = 0.0;
double currentVal = 0.0;
double imagVal = 0.0;
bool isImaginary = false;
char pendingOp = 0;
bool hasOperandA = false;
bool resetNextDigit = false;
String topLine = "0";
String botLine = "";

// Saved state for double-tap A (clear)
bool waitingDoubleA = false;
unsigned long lastATime = 0;
double savedOperandA_A = 0.0;
double savedCurrentVal_A = 0.0;
double savedImagVal_A = 0.0;
bool savedIsImaginary_A = false;
char savedPendingOp_A = 0;
bool savedHasOperandA_A = false;
bool savedResetNextDigit_A = false;
String savedTopA = "0";
String savedBotA = "";

// Double-tap * (=)
bool waitingDoubleStar = false;
unsigned long lastStarTime = 0;

String fmtNum(double v, int decimals = 4) {
  if (fabs(v) < 1e-9) v = 0.0;
  char buf[24];
  dtostrf(v, 0, decimals, buf);
  String s(buf);
  s.trim();
  if (s.indexOf('.') >= 0) {
    while (s.endsWith("0")) s.remove(s.length() - 1);
    if (s.endsWith(".")) s.remove(s.length() - 1);
  }
  return s;
}

void renderLcd() {
  lcd.clear();
  lcd.setCursor(0, 0);
  lcd.print(topLine.substring(0, 16));
  lcd.setCursor(0, 1);
  lcd.print(botLine.substring(0, 16));
}

double computeBinary(double a, double b, char op) {
  switch (op) {
    case '+': return a + b;
    case '-': return a - b;
    case '*': return a * b;
    case '/': return (fabs(b) > 1e-12) ? (a / b) : 0.0;
    default:  return b;
  }
}

double factorialClamped(double n) {
  long k = (long)(n + (n >= 0.0 ? 0.5 : -0.5));
  if (k < 0) return 0.0;
  if (k > 12) k = 12;
  double out = 1.0;
  for (long i = 2; i <= k; i++) out *= (double)i;
  return out;
}

void clearCalc() {
  operandA = 0.0;
  currentVal = 0.0;
  imagVal = 0.0;
  isImaginary = false;
  pendingOp = 0;
  hasOperandA = false;
  resetNextDigit = false;
  waitingDoubleA = false;
  waitingDoubleStar = false;
  topLine = "0";
  botLine = "CLR";
  renderLcd();
}

void applyAddOp() {
  char op = '+';
  isImaginary = false;
  imagVal = 0.0;
  if (hasOperandA && !resetNextDigit) {
    currentVal = computeBinary(operandA, currentVal, pendingOp);
  }
  operandA = currentVal;
  pendingOp = op;
  hasOperandA = true;
  resetNextDigit = true;
  topLine = fmtNum(operandA) + pendingOp;
  botLine = fmtNum(operandA);
  renderLcd();
}

void applyEquals() {
  if (hasOperandA) {
    double res = computeBinary(operandA, currentVal, pendingOp);
    topLine = fmtNum(operandA) + pendingOp + fmtNum(currentVal);
    botLine = "= " + fmtNum(res);
    currentVal = res;
    hasOperandA = false;
    pendingOp = 0;
    resetNextDigit = true;
    isImaginary = false;
    imagVal = 0.0;
    renderLcd();
  }
}

void applySqrt() {
  if (hasOperandA && !resetNextDigit) {
    currentVal = computeBinary(operandA, currentVal, pendingOp);
    hasOperandA = false;
    pendingOp = 0;
  }
  if (currentVal < 0.0) {
    imagVal = sqrt(-currentVal);
    isImaginary = true;
    topLine = "sqrt(" + fmtNum(currentVal) + ")";
    botLine = "= " + fmtNum(imagVal) + "i";
    currentVal = 0.0;
    resetNextDigit = true;
  } else {
    isImaginary = false;
    imagVal = 0.0;
    double res = sqrt(currentVal);
    topLine = "sqrt(" + fmtNum(currentVal) + ")";
    botLine = "= " + fmtNum(res);
    currentVal = res;
    resetNextDigit = true;
  }
  renderLcd();
}

void saveStateForA() {
  savedOperandA_A = operandA;
  savedCurrentVal_A = currentVal;
  savedImagVal_A = imagVal;
  savedIsImaginary_A = isImaginary;
  savedPendingOp_A = pendingOp;
  savedHasOperandA_A = hasOperandA;
  savedResetNextDigit_A = resetNextDigit;
  savedTopA = topLine;
  savedBotA = botLine;
}

void restoreStateForA() {
  operandA = savedOperandA_A;
  currentVal = savedCurrentVal_A;
  imagVal = savedImagVal_A;
  isImaginary = savedIsImaginary_A;
  pendingOp = savedPendingOp_A;
  hasOperandA = savedHasOperandA_A;
  resetNextDigit = savedResetNextDigit_A;
  topLine = savedTopA;
  botLine = savedBotA;
}

void setup() {
  Serial.begin(9600);
  lcd.begin(16, 2);
  renderLcd();
}

void loop() {
  unsigned long now = millis();

  if (waitingDoubleA && (now - lastATime > DOUBLE_TAP_MS)) {
    waitingDoubleA = false;
    restoreStateForA();
    applyAddOp();
  }

  if (waitingDoubleStar && (now - lastStarTime > DOUBLE_TAP_MS)) {
    waitingDoubleStar = false;
    applySqrt();
  }

  char key = keypad.getKey();
  if (!key) return;

  if (key == 'A') {
    if (waitingDoubleA && (now - lastATime <= DOUBLE_TAP_MS)) {
      clearCalc();
    } else {
      waitingDoubleStar = false;
      saveStateForA();
      waitingDoubleA = true;
      lastATime = now;
    }
    return;
  }

  if (key == '*') {
    if (waitingDoubleStar && (now - lastStarTime <= DOUBLE_TAP_MS)) {
      waitingDoubleStar = false;
      applyEquals();
    } else {
      waitingDoubleA = false;
      waitingDoubleStar = true;
      lastStarTime = now;
    }
    return;
  }

  if (waitingDoubleA) {
    waitingDoubleA = false;
    restoreStateForA();
    applyAddOp();
  }
  if (waitingDoubleStar) {
    waitingDoubleStar = false;
    applySqrt();
  }

  if (key >= '0' && key <= '9') {
    int digit = key - '0';
    isImaginary = false;
    imagVal = 0.0;
    if (resetNextDigit) {
      currentVal = 0.0;
      resetNextDigit = false;
      if (!hasOperandA) topLine = "";
    }
    currentVal = (currentVal * 10.0) + digit;

    if (hasOperandA) {
      topLine = fmtNum(operandA) + pendingOp + fmtNum(currentVal);
    } else {
      topLine = fmtNum(currentVal);
    }
    botLine = fmtNum(currentVal);
    renderLcd();
  } else if (key == 'B' || key == 'C' || key == 'D') {
    char op = (key == 'B') ? '-' : (key == 'C') ? '/' : '*';
    isImaginary = false;
    imagVal = 0.0;
    if (hasOperandA && !resetNextDigit) {
      currentVal = computeBinary(operandA, currentVal, pendingOp);
    }
    operandA = currentVal;
    pendingOp = op;
    hasOperandA = true;
    resetNextDigit = true;
    topLine = fmtNum(operandA) + pendingOp;
    botLine = fmtNum(operandA);
    renderLcd();
  } else if (key == '#') {
    if (hasOperandA && !resetNextDigit) {
      currentVal = computeBinary(operandA, currentVal, pendingOp);
      hasOperandA = false;
      pendingOp = 0;
    }
    isImaginary = false;
    imagVal = 0.0;
    double res = factorialClamped(currentVal);
    topLine = fmtNum(currentVal, 0) + "!";
    botLine = "= " + fmtNum(res);
    currentVal = res;
    resetNextDigit = true;
    renderLcd();
  }
}
