// Модуль датчиков / входных сигналов

// Библиотеки ---------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------

#include "MatrixKeyboard.h"
#include <CommonIncludes.h>

// Настройки ---------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------

#define CHECK_KEYBOARD_PERIOD 150.0                 // Периодичность опроса клавиатуры для защиты от дребезга (мс)
#define LED_FLASH_PERIOD 0.2                        // Скорость мигания диодов в режиме мигания (время удержания одного состояния в сек.)

// Сетевые настройки
byte deviceChannel = 90;                            // Частотный канал (допустимы 0-125)
byte deviceID = 39;                                 // ID устройства (от 1 до ADDRESS_LENGTH-1, ID=0 - мастер. Используется как индекс в массиве address чтобы получить 5ти байтный адрес трубы)

// Расположение пинов
#define PIN_RADIO_CE 9                              // Пин CE радиомодуля
#define PIN_RADIO_CS 10                             // Пин CS радимодуля
#define PIN_RUN_LED   4                             // Светодиод "включен" (зажигается после успешной инициализации)
#define PIN_LINK_LED  5                             // Светодиод связи
#define PIN_KEY_LED  6                              // Светодиод подтверждения отправки нажатия кнопки
#define PIN_YELLOW_LED  3                           // Желтый светодиод для различных задач
#define PIN_RED_LED  7                              // Красный светодиод для различных задач

// Расположение пинов клавиатуры. С - столбец, R - строка. Нумерация с 0.
// Комменты справа - номер пина на клавиатуре, слево направо начиная с 1
// Первый столбец комментов (левый) для черной толстой клавиатуры, если смотреть на лицевую сторону кнопок, выводы внизу
// Второй столбец комментов (правый) для тонкой черно-сине-красной клавиатуры на наклейке, если шлейф лицом к тебе, клавиатура тоже лицом к тебе
#define PIN_C_0 A2  // 3  // 5
#define PIN_C_1 A0  // 1  // 6
#define PIN_C_2 A4  // 5  // 7
#define PIN_R_0 A1  // 2  // 1
#define PIN_R_1 2   // 7  // 2
#define PIN_R_2 A5  // 6  // 3
#define PIN_R_3 A3  // 4  // 4

#define NO_LINK_REBOOT_TIMEOUT 10.0                   // Время после которого пр отсутствии связи со всеми устройствами устройство автоматически перезагрузится (секунды, float)

// Название этого устройства для вывода в отладочный интерфейс
#define DEVICE_TYPE_NAME "Пульт дистанционного управления."

// Глобальные переменные ---------------------------------------------------------------------------------------------------------------------------------------------------------------------------
MatrixKeyboard keyboard(PIN_C_0, PIN_C_1, PIN_C_2, PIN_R_0, PIN_R_1, PIN_R_2, PIN_R_3);
bool redLed = false;                                  // Состояние красного диода
bool yellowLed = false;                               // Состояние желтого диода
bool redLedFlashing = false;                          // Режим миания красного диода
bool yellowLedFlashing = false;                       // Режим мигания желтого диода

// Действия при запуске ----------------------------------------------------------------------------------------------------------------------------------------------------------------------------
void setup(void)
{
  // Пины светодиодов
  pinMode(PIN_KEY_LED, OUTPUT);
  pinMode(PIN_YELLOW_LED, OUTPUT);
  pinMode(PIN_RED_LED, OUTPUT);
  digitalWrite(PIN_KEY_LED, false);
  digitalWrite(PIN_YELLOW_LED, false);
  digitalWrite(PIN_RED_LED, false);

  // Инициализация общего для всех модулей аппаратного обеспечения
  CommonHardwareInit(DEVICE_TYPE_NAME,PIN_RUN_LED,PIN_LINK_LED,PIN_RADIO_CE,PIN_RADIO_CS,deviceID,deviceChannel);

  // Обнуление неиспользуемых частей сообщения
  telegram.type = TelType::Null;
  telegram.flag = TelFlag::Null;
}

// Главный цикл ------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------
void loop(void)
{
  // Периодический опрос клавиатуры
  static char pressedKey = 0;     // Нажатая клавиша
  static char lastPressedKey = 0; // Последняя не переданная по связи нажатая клавиша
  static bool resetCheckKeyboardTimer = false;
  static TonTimer checkKeyboardTimer;
  checkKeyboardTimer.Parameters(!resetCheckKeyboardTimer,CHECK_KEYBOARD_PERIOD,TimeFormat::Miliseconds);
  resetCheckKeyboardTimer = false;
  if (checkKeyboardTimer.Q()) {
    resetCheckKeyboardTimer = true;
    pressedKey = keyboard.CheckKeyboard();
    if (debugInfoToSerial) {
      Serial.println(pressedKey);
    }
  }

  // Запоминание последней нажатой клавиши до момента отправки этой информации
  if (pressedKey != 0) {
    lastPressedKey = pressedKey;
    digitalWrite(PIN_KEY_LED, true); // Была нажата какая-либо кнопка - включить белый светодиод необходимости передачи
  }

  // Формирование ответной ACK Payload телеграммы
  // telegram.type = TelType::Reply;
  telegram.type = TelType::Reply;
  telegram.flag = TelFlag::Null;
  telegram.data = lastPressedKey;
  // Сжать телеграмму
  unsigned int _compressedTelegram = CompressSimpleTelegram(telegram);
  // Отправить сжатую - записать телеметрию в трубу 1, открытую для чтения по адресу deviceID
  radio.writeAckPayload(1, &_compressedTelegram, sizeof(_compressedTelegram));

  // Прием передача телеграмм
  linkOk = false;
  if (radio.available()) {
    if (debugInfoToSerial) {
      Serial.println(F("Получены новые данные по радиосвязи."));
      Serial.println(F("Предыдущий отправленный ACKPayload:"));
      PrintTelegramToSerial(telegram);
    }
    byte _size = radio.getDynamicPayloadSize();  // Определить кол-во полученных байт
    _compressedTelegram = 0;
    radio.read(&_compressedTelegram, _size);     // Прочитать полученные байты в _compressedTelegram
    telegram = DecompressSimpleTelegram(_compressedTelegram);
    if (debugInfoToSerial) {
      Serial.println(F("Получена команда."));
      PrintTelegramToSerial(telegram);
    }
    linkOk = true;
    yellowLed = bitRead(telegram.data,0);
    redLed = bitRead(telegram.data,1);
    yellowLedFlashing = bitRead(telegram.data,2);
    redLedFlashing = bitRead(telegram.data,3);
    if (debugInfoToSerial) {
      Serial.println(F("Это команда управления выходами."));
      PRINT("Желтый: ");
      PRINTL_DATA(yellowLed);
      PRINT("Красный: ");
      PRINTL_DATA(redLed);
      PRINT("Желтый мигание: ");
      PRINTL_DATA(yellowLedFlashing);
      PRINT("Красный мигание: ");
      PRINTL_DATA(redLedFlashing);
      Serial.println();
    }
    digitalWrite(PIN_KEY_LED, false);
    // Сбросить lastPressedKey после успешной отправки
    lastPressedKey = 0;
  }

  // Общий код для главного цикла для всех модулей
  CommonMainLoop(PIN_LINK_LED,!linkOk,NO_LINK_REBOOT_TIMEOUT);

  // Таймеры мигания диодов
  static TonTimer yellowTimerOn;
  static TonTimer redTimerOn;
  static TonTimer yellowTimerOff;
  static TonTimer redTimerOff;
  // Текущее состояние диодов при мигании
  static bool redLedFlashState = true;
  static bool yellowLedFlashState = true;
  // Работа таймеров включения и выключения при мигании
  yellowTimerOn.Parameters(yellowLed && yellowLedFlashing && !yellowLedFlashState,LED_FLASH_PERIOD);
  yellowTimerOff.Parameters(yellowLed && yellowLedFlashing && yellowLedFlashState,LED_FLASH_PERIOD);
  redTimerOn.Parameters(redLed && redLedFlashing && !redLedFlashState,LED_FLASH_PERIOD);
  redTimerOff.Parameters(redLed && redLedFlashing && redLedFlashState,LED_FLASH_PERIOD);
  // Переключения состояния при мигании
  if (yellowTimerOn.Q()) yellowLedFlashState = true;
  if (yellowTimerOff.Q()) yellowLedFlashState = false;
  if (redTimerOn.Q()) redLedFlashState = true;
  if (redTimerOff.Q()) redLedFlashState = false;
  // Если мигание отключено - начать в будущем новое мигание со включенного состояния
  if (!yellowLedFlashing) yellowLedFlashState = true;
  if (!redLedFlashing) redLedFlashState = true;
  // Запись состояния диодов
  digitalWrite(PIN_YELLOW_LED,yellowLed && (!yellowLedFlashing || yellowLedFlashState));
  digitalWrite(PIN_RED_LED,redLed && (!redLedFlashing || redLedFlashState));
}
