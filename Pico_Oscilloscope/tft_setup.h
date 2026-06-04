/*
 * Конфигурация TFT_eSPI для экрана 2.8" Touch Shield
 * Raspberry Pi Pico + Arduino IDE
 */

#define ILI9341_DRIVER        // Драйвер для 2.8" экрана (ILI9341)
// #define ST7796_DRIVER       // Раскомментируйте если экран на ST7796

// Разрешение экрана
#define TFT_WIDTH  240
#define TFT_HEIGHT 320

// Пины для подключения дисплея
#define TFT_CS     9     // Chip Select
#define TFT_DC     8     // Data/Command
#define TFT_RST    -1    // Сброс (не используется, можно -1)
#define TFT_BL     13    // Подсветка

// Пины аппаратного SPI (должны совпадать с распиновкой Pico)
#define TFT_MOSI   11    // SPI Data
#define TFT_MISO   12    // SPI Data In (не используется для дисплея)
#define TFT_SCLK   10    // SPI Clock

// Пины сенсора
#define TOUCH_CS   15    // Touch Chip Select
#define TOUCH_IRQ  14    // Touch Interrupt (опционально)

// Частоты SPI
#define SPI_FREQUENCY      40000000   // 40 MHz
#define SPI_READ_FREQUENCY 20000000   // 20 MHz для чтения
#define SPI_TOUCH_FREQUENCY 2500000   // 2.5 MHz для сенсора

// Включение подсветки (HIGH = включена)
#define TFT_BACKLIGHT_ON HIGH

// Загрузка шрифтов
#define LOAD_GLCD
#define LOAD_FONT2
#define LOAD_FONT4
#define LOAD_FONT6
#define LOAD_FONT7
#define LOAD_FONT8
#define LOAD_GFXFF
#define SMOOTH_FONT

// Использование SPI порта 0 (по умолчанию для Pico)
#define TFT_SPI_PORT 0

// Оптимизация для RP2040 (работает только с пакетом Earle Philhower)
// Раскомментируйте для повышения производительности:
// #define RP2040_PIO_SPI