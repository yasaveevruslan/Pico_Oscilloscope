/*
 * ╔══════════════════════════════════════════════════════════════════════════════╗
 * ║     Осциллограф + Генератор сигналов на RP2040 Zero + TFT 2.8" Touch Shield  ║
 * ║                     Версия: 1.0 - Единый файл                                 ║
 * ╚══════════════════════════════════════════════════════════════════════════════╝
 * 
 * Подключения согласно таблице:
 * - TFT дисплей (SPI0): CS=9, DC=8, SCLK=10, MOSI=11, BL=13
 * - Сенсорный экран: TP_CS=15, TP_IRQ=14
 * - AD9833 генератор: CS=5, SCLK=10 (общий), MOSI=11 (общий)
 * - Энкодер KY-040: CLK=4, DT=3, SW=2
 * - Кнопки: Режим=0, Старт/Стоп=1
 * - АЦП сигнала: GP26 (ADC0)
 * - АЦП батареи: GP27 (ADC1)
 */

//==============================================================================
// НАСТРОЙКИ TFT (ДОЛЖНЫ БЫТЬ ПЕРЕД ПОДКЛЮЧЕНИЕМ БИБЛИОТЕК)
//==============================================================================
#define ILI9341_DRIVER
#define TFT_WIDTH  240
#define TFT_HEIGHT 320
#define TFT_RGB_ORDER TFT_BGR
#define TFT_CS   9
#define TFT_DC   8
#define TFT_RST  -1
#define TFT_SCLK 10
#define TFT_MOSI 11
#define TFT_BL   13
#define TFT_BACKLIGHT_ON HIGH
#define TOUCH_CS  15
#define TOUCH_CLK TFT_SCLK
#define TOUCH_DIN TFT_MOSI
#define SPI_FREQUENCY        40000000
#define SPI_READ_FREQUENCY   20000000
#define SPI_TOUCH_FREQUENCY  2500000
#define LOAD_GLCD
#define LOAD_FONT2
#define LOAD_FONT4
#define LOAD_FONT6
#define SMOOTH_FONT

//==============================================================================
// ПОДКЛЮЧЕНИЕ БИБЛИОТЕК
//==============================================================================
#include <SPI.h>
#include <TFT_eSPI.h>
#include <XPT2046_Touchscreen.h>
#define ENCODER_USE_INTERRUPTS
#include <Encoder.h>
#include <Bounce2.h>

//==============================================================================
// ПИНЫ И КОНСТАНТЫ
//==============================================================================
// Пины
#define PIN_AD9833_CS     5
#define PIN_ENC_CLK       4
#define PIN_ENC_DT        3
#define PIN_ENC_SW        2
#define PIN_BTN_MODE      0
#define PIN_BTN_RUNSTOP   1
#define PIN_ADC_SIGNAL    26
#define PIN_ADC_BATTERY   27
#define PIN_TOUCH_IRQ     14
#define PIN_LCD_BL        13

// Режимы работы
#define MODE_OSCILLOSCOPE  0
#define MODE_GENERATOR     1

// Параметры осциллографа
#define SCREEN_WIDTH       240
#define SCREEN_HEIGHT      320
#define GRAPH_TOP          40
#define GRAPH_BOTTOM       280
#define GRAPH_HEIGHT       (GRAPH_BOTTOM - GRAPH_TOP)
#define GRAPH_LEFT         40
#define GRAPH_RIGHT        220
#define GRAPH_WIDTH        (GRAPH_RIGHT - GRAPH_LEFT)
#define SAMPLES_COUNT      180

// Параметры АЦП
#define ADC_RESOLUTION     4095.0
#define ADC_VREF           3.3
#define ADC_MAX_VOLTAGE    3.3

// Параметры генератора
#define MIN_FREQ           1
#define MAX_FREQ           10000
#define DEFAULT_FREQ       1000

// Цвета
#define COLOR_BACKGROUND   TFT_BLACK
#define COLOR_GRID         TFT_DARKGREY
#define COLOR_SIGNAL       TFT_CYAN
#define COLOR_TEXT         TFT_WHITE
#define COLOR_CURSOR       TFT_RED
#define COLOR_BUTTON       TFT_BLUE
#define COLOR_BUTTON_TEXT  TFT_WHITE
#define COLOR_ACTIVE       TFT_GREEN

//==============================================================================
// ГЛОБАЛЬНЫЕ ПЕРЕМЕННЫЕ
//==============================================================================
TFT_eSPI tft = TFT_eSPI();
XPT2046_Touchscreen touch(TOUCH_CS, PIN_TOUCH_IRQ);
Encoder encoder(PIN_ENC_CLK, PIN_ENC_DT);
Bounce btnMode = Bounce();
Bounce btnRunStop = Bounce();
Bounce encButton = Bounce();

// Состояния
int currentMode = MODE_OSCILLOSCOPE;
bool isRunning = true;
bool generatorEnabled = false;

// Данные осциллографа
int samples[SAMPLES_COUNT];
float voltageDivider = 1.0;
int timeBase = 100;
int triggerLevel = 50;

// Данные генератора
unsigned long generatorFreq = DEFAULT_FREQ;
int generatorAmp = 100;
int generatorOffset = 0;
int waveformType = 0;

// Батарея
float batteryVoltage = 0.0;
float batteryDivider = 2.0;
float measuredFrequency = 0.0;

// Время последнего обновления
unsigned long lastMeasureTime = 0;

//==============================================================================
// ПРОТОТИПЫ ФУНКЦИЙ
//==============================================================================
void setup();
void loop();
void initHardware();
void drawUI();
void drawOscilloscopeGrid();
void drawGeneratorUI();
void updateOscilloscope();
void updateGenerator();
void captureSamples();
void drawSignal();
void setGeneratorFrequency(unsigned long freq);
void setWaveformType(int type);
void setGeneratorEnabled(bool enable);
void checkTouch();
void checkButtonsAndEncoder();
void updateBatteryVoltage();
float readBatteryVoltage();
void drawButton(int x, int y, int w, int h, const char* text, uint16_t color, bool inverted);
void drawStatusBar();
void handleModeSwitch();
void handleRunStop();
void handleEncoderChange(int change);
void drawWaveformPreview();

//==============================================================================
// ИНИЦИАЛИЗАЦИЯ
//==============================================================================
void setup() {
    Serial.begin(115200);
    delay(100);
    Serial.println("\n\n=== RP2040 Oscilloscope + Generator ===");
    
    initHardware();
    
    // Настройка SPI для AD9833
    SPI.begin();
    pinMode(PIN_AD9833_CS, OUTPUT);
    digitalWrite(PIN_AD9833_CS, HIGH);
    
    // Инициализация дисплея
    tft.init();
    tft.setRotation(1);
    tft.fillScreen(COLOR_BACKGROUND);
    tft.setTextColor(COLOR_TEXT, COLOR_BACKGROUND);
    tft.setTextSize(1);
    
    // Включаем подсветку
    pinMode(PIN_LCD_BL, OUTPUT);
    digitalWrite(PIN_LCD_BL, HIGH);
    
    // Настройка АЦП
    analogReadResolution(12);
    
    // Начальное состояние
    setGeneratorEnabled(false);
    drawUI();
    
    Serial.println("Setup complete");
}

void initHardware() {
    // Настройка кнопок с антидребезгом
    btnMode.attach(PIN_BTN_MODE, INPUT_PULLUP);
    btnMode.interval(50);
    
    btnRunStop.attach(PIN_BTN_RUNSTOP, INPUT_PULLUP);
    btnRunStop.interval(50);
    
    encButton.attach(PIN_ENC_SW, INPUT_PULLUP);
    encButton.interval(50);
    
    // Инициализация сенсорного экрана
    touch.begin();
    touch.setRotation(1);
}

//==============================================================================
// ГЛАВНЫЙ ЦИКЛ
//==============================================================================
void loop() {
    checkButtonsAndEncoder();
    checkTouch();
    
    if (currentMode == MODE_OSCILLOSCOPE) {
        if (isRunning) {
            updateOscilloscope();
        }
        updateBatteryVoltage();
        drawStatusBar();
    } else {
        updateGenerator();
        drawWaveformPreview();
    }
    
    delay(10);
}

//==============================================================================
// ФУНКЦИИ ИНТЕРФЕЙСА
//==============================================================================
void drawUI() {
    tft.fillScreen(COLOR_BACKGROUND);
    
    if (currentMode == MODE_OSCILLOSCOPE) {
        drawOscilloscopeGrid();
    } else {
        drawGeneratorUI();
    }
    
    drawStatusBar();
}

void drawOscilloscopeGrid() {
    tft.drawRect(GRAPH_LEFT-1, GRAPH_TOP-1, GRAPH_WIDTH+2, GRAPH_HEIGHT+2, COLOR_GRID);
    
    for (int x = GRAPH_LEFT; x <= GRAPH_RIGHT; x += GRAPH_WIDTH / 10) {
        tft.drawLine(x, GRAPH_TOP, x, GRAPH_BOTTOM, COLOR_GRID);
    }
    
    for (int y = GRAPH_TOP; y <= GRAPH_BOTTOM; y += GRAPH_HEIGHT / 8) {
        tft.drawLine(GRAPH_LEFT, y, GRAPH_RIGHT, y, COLOR_GRID);
    }
    
    int zeroY = GRAPH_TOP + GRAPH_HEIGHT / 2;
    tft.drawLine(GRAPH_LEFT, zeroY, GRAPH_RIGHT, zeroY, TFT_GREEN);
    
    tft.setTextColor(COLOR_TEXT, COLOR_BACKGROUND);
    tft.setCursor(5, GRAPH_TOP);
    tft.print("+1.65V");
    tft.setCursor(5, zeroY - 4);
    tft.print("0V");
    tft.setCursor(5, GRAPH_BOTTOM - 8);
    tft.print("-1.65V");
    
    tft.setCursor(GRAPH_LEFT, GRAPH_BOTTOM + 5);
    tft.print("0");
    tft.setCursor(GRAPH_RIGHT - 20, GRAPH_BOTTOM + 5);
    tft.print(String(timeBase * 10) + "us");
}

void drawGeneratorUI() {
    tft.fillRect(0, GRAPH_TOP, SCREEN_WIDTH, GRAPH_HEIGHT, COLOR_BACKGROUND);
    tft.drawRect(GRAPH_LEFT-1, GRAPH_TOP-1, GRAPH_WIDTH+2, GRAPH_HEIGHT+2, COLOR_GRID);
    
    tft.setTextColor(COLOR_TEXT, COLOR_BACKGROUND);
    tft.setTextSize(2);
    tft.setCursor(10, GRAPH_TOP + 20);
    tft.print("Freq: ");
    tft.print(generatorFreq);
    tft.print(" Hz");
    
    tft.setTextSize(1);
    tft.setCursor(10, GRAPH_TOP + 60);
    tft.print("Type: ");
    switch(waveformType) {
        case 0: tft.print("SIN"); break;
        case 1: tft.print("SQU"); break;
        case 2: tft.print("TRI"); break;
    }
    
    tft.setCursor(10, GRAPH_TOP + 80);
    tft.print("Amp: ");
    tft.print(generatorAmp);
    tft.print("%");
    
    tft.setCursor(10, GRAPH_TOP + 100);
    tft.print("Offset: ");
    tft.print(generatorOffset);
    tft.print("%");
    
    if (generatorEnabled) {
        drawButton(GRAPH_RIGHT - 50, GRAPH_TOP + 10, 45, 25, "ON", COLOR_ACTIVE, false);
    } else {
        drawButton(GRAPH_RIGHT - 50, GRAPH_TOP + 10, 45, 25, "OFF", COLOR_BUTTON, false);
    }
}

void drawWaveformPreview() {
    tft.fillRect(GRAPH_LEFT, GRAPH_TOP, GRAPH_WIDTH, GRAPH_HEIGHT, COLOR_BACKGROUND);
    
    int prevY = -1;
    for (int x = 0; x < GRAPH_WIDTH; x++) {
        float phase = (float)x / GRAPH_WIDTH;
        float value = 0;
        
        switch(waveformType) {
            case 0:
                value = sin(phase * 2 * PI);
                break;
            case 1:
                value = (phase < 0.5) ? 1.0 : -1.0;
                break;
            case 2:
                if (phase < 0.5) value = phase * 4 - 1;
                else value = (1 - phase) * 4 - 1;
                break;
        }
        
        value = value * (generatorAmp / 100.0);
        value = value + (generatorOffset / 100.0);
        
        int y = GRAPH_TOP + (GRAPH_HEIGHT / 2) - (int)(value * GRAPH_HEIGHT / 2);
        y = constrain(y, GRAPH_TOP, GRAPH_BOTTOM);
        
        int screenX = GRAPH_LEFT + x;
        
        if (prevY >= 0) {
            tft.drawLine(screenX - 1, prevY, screenX, y, COLOR_SIGNAL);
        }
        prevY = y;
    }
}

void drawButton(int x, int y, int w, int h, const char* text, uint16_t color, bool inverted) {
    if (inverted) {
        tft.fillRect(x, y, w, h, TFT_WHITE);
        tft.drawRect(x, y, w, h, color);
        tft.setTextColor(color, TFT_WHITE);
    } else {
        tft.fillRect(x, y, w, h, color);
        tft.drawRect(x, y, w, h, TFT_WHITE);
        tft.setTextColor(COLOR_BUTTON_TEXT, color);
    }
    
    tft.setTextSize(1);
    int textWidth = strlen(text) * 6;
    tft.setCursor(x + (w - textWidth) / 2, y + (h - 8) / 2);
    tft.print(text);
}

void drawStatusBar() {
    tft.fillRect(0, 0, SCREEN_WIDTH, 20, COLOR_BUTTON);
    tft.setTextColor(COLOR_TEXT);
    tft.setTextSize(1);
    
    tft.setCursor(5, 5);
    if (currentMode == MODE_OSCILLOSCOPE) {
        tft.print("MODE: OSC");
    } else {
        tft.print("MODE: GEN");
    }
    
    tft.setCursor(80, 5);
    if (isRunning) {
        tft.print("RUN");
    } else {
        tft.print("HOLD");
    }
    
    tft.setCursor(140, 5);
    tft.print(String(batteryVoltage, 1) + "V");
    
    if (currentMode == MODE_OSCILLOSCOPE && measuredFrequency > 0) {
        tft.setCursor(190, 5);
        tft.print(String(measuredFrequency) + "Hz");
    }
    
    tft.drawLine(0, 20, SCREEN_WIDTH, 20, TFT_WHITE);
}

//==============================================================================
// ФУНКЦИИ ОСЦИЛЛОГРАФА
//==============================================================================
void updateOscilloscope() {
    captureSamples();
    drawSignal();
}

void captureSamples() {
    for (int i = 0; i < SAMPLES_COUNT; i++) {
        samples[i] = analogRead(PIN_ADC_SIGNAL);
        delayMicroseconds(timeBase);
    }
}

void drawSignal() {
    tft.fillRect(GRAPH_LEFT, GRAPH_TOP, GRAPH_WIDTH, GRAPH_HEIGHT, COLOR_BACKGROUND);
    drawOscilloscopeGrid();
    
    int prevY = -1;
    for (int i = 0; i < SAMPLES_COUNT; i++) {
        float voltage = (samples[i] / ADC_RESOLUTION) * ADC_VREF * voltageDivider;
        int y = GRAPH_TOP + (GRAPH_HEIGHT / 2) - (int)((voltage / (ADC_VREF / 2)) * (GRAPH_HEIGHT / 2));
        y = constrain(y, GRAPH_TOP, GRAPH_BOTTOM);
        
        int screenX = GRAPH_LEFT + i;
        
        if (prevY >= 0) {
            tft.drawLine(screenX - 1, prevY, screenX, y, COLOR_SIGNAL);
        }
        prevY = y;
    }
}

//==============================================================================
// ФУНКЦИИ ГЕНЕРАТОРА (AD9833)
//==============================================================================
void updateGenerator() {
    static unsigned long lastFreq = 0;
    if (lastFreq != generatorFreq && generatorEnabled) {
        setGeneratorFrequency(generatorFreq);
        lastFreq = generatorFreq;
    }
}

void setGeneratorFrequency(unsigned long freq) {
    const unsigned long MASTER_CLOCK = 25000000;
    unsigned long freqWord = (freq * 268435456UL) / MASTER_CLOCK;
    
    uint16_t freqLSB = freqWord & 0x3FFF;
    uint16_t freqMSB = (freqWord >> 14) & 0x3FFF;
    
    digitalWrite(PIN_AD9833_CS, LOW);
    SPI.beginTransaction(SPISettings(4000000, MSBFIRST, SPI_MODE2));
    SPI.transfer16(0x2100);
    SPI.transfer16(freqLSB | 0x4000);
    SPI.transfer16(freqMSB | 0x4000);
    SPI.endTransaction();
    digitalWrite(PIN_AD9833_CS, HIGH);
    
    setWaveformType(waveformType);
    
    Serial.print("Generator set to: ");
    Serial.print(freq);
    Serial.println(" Hz");
}

void setWaveformType(int type) {
    uint16_t command = 0x2000;
    
    switch(type) {
        case 0: command = 0x2000; break;
        case 1: command = 0x2028; break;
        case 2: command = 0x2002; break;
    }
    
    digitalWrite(PIN_AD9833_CS, LOW);
    SPI.beginTransaction(SPISettings(4000000, MSBFIRST, SPI_MODE2));
    SPI.transfer16(command);
    SPI.endTransaction();
    digitalWrite(PIN_AD9833_CS, HIGH);
}

void setGeneratorEnabled(bool enable) {
    generatorEnabled = enable;
    
    if (enable) {
        setGeneratorFrequency(generatorFreq);
        setWaveformType(waveformType);
    } else {
        digitalWrite(PIN_AD9833_CS, LOW);
        SPI.beginTransaction(SPISettings(4000000, MSBFIRST, SPI_MODE2));
        SPI.transfer16(0x0000);
        SPI.endTransaction();
        digitalWrite(PIN_AD9833_CS, HIGH);
    }
}

//==============================================================================
// ФУНКЦИИ УПРАВЛЕНИЯ
//==============================================================================
void checkTouch() {
    if (touch.touched()) {
        TS_Point p = touch.getPoint();
        int x = map(p.x, 0, 4095, 0, SCREEN_WIDTH);
        int y = map(p.y, 0, 4095, 0, SCREEN_HEIGHT);
        
        if (currentMode == MODE_GENERATOR) {
            if (x >= GRAPH_RIGHT - 50 && x <= GRAPH_RIGHT - 5 &&
                y >= GRAPH_TOP + 10 && y <= GRAPH_TOP + 35) {
                setGeneratorEnabled(!generatorEnabled);
                drawGeneratorUI();
                drawWaveformPreview();
            }
        }
    }
}

void checkButtonsAndEncoder() {
    btnMode.update();
    btnRunStop.update();
    encButton.update();
    
    static long lastEncoderPos = 0;
    long newPos = encoder.read();
    if (newPos != lastEncoderPos) {
        int change = (newPos > lastEncoderPos) ? 1 : -1;
        handleEncoderChange(change);
        lastEncoderPos = newPos;
    }
    
    if (encButton.fell()) {
        if (currentMode == MODE_OSCILLOSCOPE) {
            if (timeBase == 100) timeBase = 500;
            else if (timeBase == 500) timeBase = 1000;
            else if (timeBase == 1000) timeBase = 5000;
            else if (timeBase == 5000) timeBase = 10000;
            else timeBase = 100;
            drawOscilloscopeGrid();
        } else {
            waveformType = (waveformType + 1) % 3;
            if (generatorEnabled) setWaveformType(waveformType);
            drawGeneratorUI();
        }
    }
    
    if (btnMode.fell()) {
        handleModeSwitch();
    }
    
    if (btnRunStop.fell()) {
        handleRunStop();
    }
}

void handleEncoderChange(int change) {
    if (currentMode == MODE_OSCILLOSCOPE) {
        triggerLevel += change * 5;
        triggerLevel = constrain(triggerLevel, 0, 100);
        tft.setTextColor(COLOR_CURSOR, COLOR_BACKGROUND);
        tft.setCursor(GRAPH_RIGHT + 5, GRAPH_TOP + triggerLevel * GRAPH_HEIGHT / 100);
        tft.print("Trig");
        delay(100);
        tft.fillRect(GRAPH_RIGHT + 5, GRAPH_TOP + triggerLevel * GRAPH_HEIGHT / 100, 30, 10, COLOR_BACKGROUND);
    } else {
        long newFreq = generatorFreq + change * 10;
        if (newFreq >= MIN_FREQ && newFreq <= MAX_FREQ) {
            generatorFreq = newFreq;
            if (generatorEnabled) setGeneratorFrequency(generatorFreq);
            drawGeneratorUI();
        }
    }
}

void handleModeSwitch() {
    currentMode = (currentMode == MODE_OSCILLOSCOPE) ? MODE_GENERATOR : MODE_OSCILLOSCOPE;
    drawUI();
    if (currentMode == MODE_GENERATOR) {
        drawWaveformPreview();
    }
}

void handleRunStop() {
    isRunning = !isRunning;
    drawStatusBar();
}

//==============================================================================
// ФУНКЦИИ БАТАРЕИ
//==============================================================================
void updateBatteryVoltage() {
    static unsigned long lastUpdate = 0;
    if (millis() - lastUpdate > 1000) {
        batteryVoltage = readBatteryVoltage();
        lastUpdate = millis();
    }
}

float readBatteryVoltage() {
    int raw = analogRead(PIN_ADC_BATTERY);
    float voltage = (raw / ADC_RESOLUTION) * ADC_VREF;
    return voltage * batteryDivider;
}

//==============================================================================
// КОНЕЦ КОДА
//==============================================================================
