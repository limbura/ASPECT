// Трехканальный ШИМ-контроллер на 12В для RGB-освещения

// Библиотеки ---------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------
#include <CommonIncludes.h>

// Настройки ---------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------

// Сетевые настройки
byte deviceChannel = 90;                              // Частотный канал (допустимы 0-125)
byte deviceID = 1;                                    // ID устройства (от 1 до ADDRESS_LENGTH-1, ID=0 - мастер. Используется как индекс в массиве address чтобы получить 5ти байтный адрес трубы)

// Расположение пинов
#define PIN_RADIO_CE 8                                // Пин CE радиомодуля
#define PIN_RADIO_CS 7                                // Пин CS радимодуля
#define PIN_RUN_LED   4                               // Пин светодиода "включен" (зажигается после успешной инициализации)
#define PIN_LINK_LED  5                               // Светодиод связи
#define PIN_OUT_LED  6                                // Светодиод включенной светодиодной ленты (хотя бы один канал не 0)
#define PIN_R 9                                       // Красный канал
#define PIN_G 10                                      // Зеленый канал
#define PIN_B 3                                       // Синий канал

#define NO_LINK_REBOOT_TIMEOUT 10.0                   // Время после которого пр отсутствии связи со всеми устройствами устройство автоматически перезагрузится (секунды, float)

// Название этого устройства для вывода в отладочный интерфейс
#define DEVICE_TYPE_NAME "Трехканальный ШИМ-контроллер на 12В для RGB-освещения."

// Таблица синусов для ускорения вычислений
const uint8_t sinLUT[256] PROGMEM = {
128, 131, 134, 137, 140, 143, 146, 149, 152, 155, 158, 161, 164, 167, 170, 173, 176, 179, 182, 185, 188, 190, 193, 
196, 198, 201, 203, 206, 208, 211, 213, 215, 218, 220, 222, 224, 226, 228, 230, 232, 233, 235, 237, 238, 240, 241, 
243, 244, 245, 246, 248, 249, 249, 250, 251, 252, 253, 253, 254, 254, 254, 255, 255, 255, 255, 255, 255, 255, 254, 
254, 254, 253, 253, 252, 251, 250, 250, 249, 248, 247, 245, 244, 243, 241, 240, 239, 237, 235, 234, 232, 230, 228, 
226, 224, 222, 220, 218, 216, 213, 211, 209, 206, 204, 201, 198, 196, 193, 190, 188, 185, 182, 179, 176, 174, 171, 
168, 165, 162, 159, 156, 153, 149, 146, 143, 140, 137, 134, 131, 128, 125, 121, 118, 115, 112, 109, 106, 103, 100, 
97, 94, 91, 88, 85, 82, 79, 76, 73, 70, 68, 65, 62, 59, 57, 54, 52, 49, 47, 44, 42, 40, 38, 35, 33, 31, 29, 27, 25, 
23, 22, 20, 18, 17, 15, 14, 12, 11, 10, 9, 8, 7, 6, 5, 4, 3, 3, 2, 1, 1, 1, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 2, 2, 3, 
4, 5, 5, 6, 7, 8, 10, 11, 12, 13, 15, 16, 18, 20, 21, 23, 25, 27, 29, 31, 33, 35, 37, 39, 42, 44, 46, 49, 51, 54, 56, 
59, 62, 64, 67, 70, 73, 75, 78, 81, 84, 87, 90, 93, 96, 99, 102, 105, 108, 111, 115, 118, 121, 124
};

bool out = false;             // Включенное состояние нагрузки
uint8_t color = 0;            // Счетчик текущего цвета от 0 до 255 (для режима синусоидального изменения)
uint16_t colorHsv = 0;        // Счетчик текущего цвета от 0 до 360 (градусов) (для режима изменения по HSV)
uint8_t r = 0;                // Красный канал RGB от 0 до 255
uint8_t g = 0;                // Зеленый канал RGB от 0 до 255
uint8_t b = 0;                // Синий канал RGB от 0 до 255
bool gammaCorrectOn = true;   // Гамма коррекция цвета вкл
bool breathOn = true;         // Эффект дыхания вкл
uint8_t brightFactor = 255;   // Коэффициент яркости для эффекта дыхания, от 0 до 255. 255 - макс яркость. Изменяется по синусу от brightConter
uint8_t brightCounter = 255;  // Счетчик текущего уровня яркости для вычисления коэффициента по синусу. Инкрементируется линейно от 0 до 255 по таймеру

// Настройки перетекания цветов
static const float COLOR_SPEED_PERIOD = 103.0;            // Время в мс через которое цвет меняется на следующий (скорость смены цветов)
static const float BRIGHT_SPEED_PERIOD = 10.0;            // Время в мс через которое цвет меняет яркость (скорость "дыхания")
static const uint8_t MIN_BRIGHT = 30;                     // Минимальная яркость "дыхания" от 0 до 255

// Действия при запуске ----------------------------------------------------------------------------------------------------------------------------------------------------------------------------
void setup(void)
{
  // Настройка частоты ШИМ на таймерах 1 и 2
  // (на 4 кГц должно быть лучше, но низкие значения почти не видны в то время как высокие кажется будто ярче)

  // Таймер 1 (пины 9, 10)
  // 980 Гц
  TCCR1A = 0b00000001;  // 8bit
  TCCR1B = 0b00001011;  // x64 fast pwm
  // 4 кГц
  // TCCR1A = 0b00000001;  // 8bit
  // TCCR1B = 0b00000010;  // x8 phase correct
  // 31.4 кГц
  // TCCR1A = 0b00000001;  // 8bit
  // TCCR1B = 0b00000001;  // x1 phase correct
  // Таймер 2 (пины 3, 11)
  // 980 Гц
  TCCR2B = 0b00000100;  // x64
  TCCR2A = 0b00000011;  // fast pwm
  // 4 кГц
  // TCCR2B = 0b00000010;  // x8
  // TCCR2A = 0b00000001;  // phase correct
  // 31.4 кГц
  // TCCR2B = 0b00000001;  // x1
  // TCCR2A = 0b00000001;  // phase correct

  // Конфигурация пинов
  pinMode(PIN_R, OUTPUT);
  pinMode(PIN_G, OUTPUT);
  pinMode(PIN_B, OUTPUT);
  digitalWrite(PIN_R, false);
  digitalWrite(PIN_G, false);
  digitalWrite(PIN_B, false);
  pinMode(PIN_OUT_LED, OUTPUT);
  digitalWrite(PIN_OUT_LED, false);

  // Инициализация общего для всех модулей аппаратного обеспечения
  CommonHardwareInit(DEVICE_TYPE_NAME,PIN_RUN_LED,PIN_LINK_LED,PIN_RADIO_CE,PIN_RADIO_CS,deviceID,deviceChannel);

  // Обнуление неиспользуемых частей сообщения
  telegram.data1 = 0;
	telegram.data2 = 0;
}

// Функции -----------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------

// Преобразует цветовую кодировку HSV в RGB, с упрощением что S и V всегда максимум. h может быть от 0 до 360 (цветовой круг)
void HSVtoRGB(uint16_t h, uint8_t &r, uint8_t &g, uint8_t &b) {
  uint8_t region = h / 60;            // 0..5
  uint8_t remainder = (h % 60) * 255 / 60;

  uint8_t p = 0;
  uint8_t q = 255 - remainder;
  uint8_t t = remainder;

  switch (region) {
    case 0: r = 255; g = t;   b = 0;   break; // R -> Y
    case 1: r = q;   g = 255; b = 0;   break; // Y -> G
    case 2: r = 0;   g = 255; b = t;   break; // G -> C
    case 3: r = 0;   g = q;   b = 255; break; // C -> B
    case 4: r = t;   g = 0;   b = 255; break; // B -> M
    default:r = 255; g = 0;   b = q;   break; // M -> R
  }
}

// Гамма-коррекция цвета для более равномерного восприятия человеком (вход от 0 до 255, выход от 0 до 255)
uint8_t gammaCorrect(uint8_t x) {
  return (uint16_t)(x * x / 255);
}

// Изменить цвет
void SetColor(uint8_t r, uint8_t g, uint8_t b) {
  uint8_t _r = r;
  uint8_t _g = g;
  uint8_t _b = b;
  // Изменение яркости для эффекта дыхания
  if (breathOn) {
    _r = (uint16_t)(_r * brightFactor / 255);
    _g = (uint16_t)(_g * brightFactor / 255);
    _b = (uint16_t)(_b * brightFactor / 255);
  }

  // Гамма-коррекция
  if (gammaCorrectOn) {
    _r = gammaCorrect(_r);
    _g = gammaCorrect(_g);
    _b = gammaCorrect(_b);
  }

  // Установка ШИМ по каналам
  analogWrite(PIN_R,_r);
  analogWrite(PIN_G,_g);
  analogWrite(PIN_B,_b);

  // ТЕСТ ГРАФИК РАБОТЫ
  // PRINT_DATA(r);
  // PRINT("\t");
  // PRINT_DATA(g);
  // PRINT("\t");
  // PRINTL_DATA(b);
}

// Главный цикл ------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------
void loop(void)
{
  // Запись статуса нагрузки
  telegram.type = TelType::Reply;
  telegram.flag = TelFlag::Null;
  telegram.data = PackBits(0,0,0,0,0,0,0,out);
  // Сжать телеграмму
  unsigned int _compressedTelegram = CompressSimpleTelegram(telegram);
  // Отправить сжатую - записать телеметрию в трубу 1, открытую для чтения по адресу deviceID
  radio.writeAckPayload(1, &_compressedTelegram, sizeof(_compressedTelegram));

  // Прием передача телеграмм
  linkOk = false;
  // if (radio.available()) {
  //   if (debugInfoToSerial) {
  //     Serial.println(F("Получены новые данные по радиосвязи."));
  //     Serial.println(F("Предыдущий отправленный ACKPayload:"));
  //     PrintTelegramToSerial(telegram);
  //   }
  //   unsigned long _compressedFullTelegram = 0;
  //   radio.read(&_compressedFullTelegram, sizeof(_compressedFullTelegram));     // Прочитать полученные байты в _compressedTelegram
  //   telegram = DecompressFullTelegram(_compressedFullTelegram);
  //   linkOk = true;
  //   if (debugInfoToSerial) {
  //     Serial.println(F("Получена команда задания цвета:"));
  //     PrintTelegramToSerial(telegram);
  //   }
  //   // Установка ШИМ по каналам
  //   analogWrite(PIN_R,telegram.data);
  //   analogWrite(PIN_G,telegram.data1);
  //   analogWrite(PIN_B,telegram.data2);
  //   // Светодиод включенного выхода
  //   out = telegram.data || telegram.data1 || telegram.data2;
  //   digitalWrite(PIN_OUT_LED,out);
  // }

  static TonTimer clockTimer;                               // Таймер по которому цвет меняется на следующий
  static bool resetClockTimer = false;
  clockTimer.Parameters(!resetClockTimer,COLOR_SPEED_PERIOD,TimeFormat::Miliseconds);
  resetClockTimer = false;

  static TonTimer brightTimer;                              // Таймер по которому цвет меняет яркость
  static bool resetBrightTimer = false;
  brightTimer.Parameters(!resetBrightTimer,BRIGHT_SPEED_PERIOD,TimeFormat::Miliseconds);
  resetBrightTimer = false;

  // Таймер изменения цвета досчитал
  if (clockTimer.Q()) {
    resetClockTimer = true;                                 // Сброс таймера
    //colorHsv = (colorHsv + 1) % 360;                      // Инкремент цвета, после 360 снова 0
    color++;                                                // Инкремент цвета, после 255 снова 0
    // HSVtoRGB(colorHsv,r,g,b);                            // Получение кода RBG по алгоритму плавного измения цвета
    // Получение цвета по синусу счетчика цвета
    r = pgm_read_byte(&sinLUT[color]);
    g = pgm_read_byte(&sinLUT[(uint8_t)(color + 85)]);      // +120°
    b = pgm_read_byte(&sinLUT[(uint8_t)(color + 170)]);     // +240°
    SetColor(r,g,b);                                        // Задать новый цвет после изменений
  }

  // Таймер изменения яркости досчитал
  if (brightTimer.Q()) {
    resetBrightTimer = true;                                // Сброс таймера
    brightCounter++;                                        // Инкремент счетчика яркости, после 255 снова 0
    brightFactor = pgm_read_byte(&sinLUT[brightCounter]);   // Получение коэффициента яркости (синуса от счетчика яркости)
    // Масштабирование результата от минимальной яркости до максимальной
    brightFactor = (uint16_t)brightFactor * (255 - MIN_BRIGHT) / 255 + MIN_BRIGHT;
    SetColor(r,g,b);                                        // Задать новый цвет после изменений
  }

  // Светодиод включенного выхода
  out = r || g || b;
  digitalWrite(PIN_OUT_LED,out);

  // Время работы в Serial
  // static uint32_t timeAfterStart = 0; // Время после запуска в сек
  // static TonTimer afterStartTimer;
  // static bool resetAfterStartTimer = false;
  // afterStartTimer.Parameters(!resetAfterStartTimer,1.0,TimeFormat::Seconds);
  // resetAfterStartTimer = false;
  // if (afterStartTimer.Q()) {
  //   resetAfterStartTimer = true;
  //   timeAfterStart++;
  //   PRINTL_DATA(timeAfterStart);
  // }

  // Профилактическая перезагрузка раз в час когда цвет переходит через начальное значение
  static TonTimer resetTimer;
  resetTimer.Parameters(true,60.0,TimeFormat::Minutes);
  static bool resetCmd = false;
  if (resetTimer.Q()) {
    resetCmd = true;
  }

  // Общий код для главного цикла для всех модулей
  // CommonMainLoop(PIN_LINK_LED,!linkOk,NO_LINK_REBOOT_TIMEOUT);
  su::Text _cmd(CommonMainLoop(PIN_LINK_LED,resetCmd,NO_LINK_REBOOT_TIMEOUT));
  if (_cmd == "gamma") {
    // Переключение гамма коррекции
    gammaCorrectOn = !gammaCorrectOn;
    PRINT("Гамма-коррекция: ");
    PRINTL_DATA(gammaCorrectOn);
  }
  if (_cmd == "breath") {
    // Переключение эффекта дыхания
    breathOn = !breathOn;
    PRINT("Эффект дыхания: ");
    PRINTL_DATA(breathOn);
  }
}
