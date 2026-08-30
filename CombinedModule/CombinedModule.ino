// Комбинированный модуль датчика и реле

// ВАЖНЫЕ ЗАМЕЧАНИЯ О ТЕКУЩЕЙ РАБОТЕ ДАТЧИКА
// Кратковременные сработки не фильтруются, фильтр работает только на повторные сработки
// Это значит что ПО всеми силами пытается детектировать даже кратковременную сработку
// Если нужно фильтровать кратковременные ложные сработки - нужно что-то поменять

#define MODULE_WITH_SENSOR                            // Подключает параметры для модулей, у которых есть датчики
#define COMBINED_MODULE                               // Подключает параметры для модулей с датчиками и реле

// Библиотеки ---------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------
#include <CommonIncludes.h>

// Настройки ---------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------

using namespace Mode;                                 // Именованные названия режимов работы модуля, определено в CommonVarsDefines

// Инверсия пинов (! если реле включается землей, удалить ! если 5V)
#define RELAY_SIGNAL_TYPE  //!

// Сетевые настройки
byte deviceChannel = 90;                              // Частотный канал (допустимы 0-125)
byte deviceID = 1;                                    // ID устройства (от 1 до ADDRESS_LENGTH-1, ID=0 - мастер. Используется как индекс в массиве address чтобы получить 5ти байтный адрес трубы)

// Расположение пинов
#define PIN_RADIO_CE 9                                // Пин CE радиомодуля
#define PIN_RADIO_CS 10                               // Пин CS радимодуля
#define PIN_RUN_LED   4                               // Светодиод "включен" (зажигается после успешной инициализации)
#define PIN_LINK_LED  5                               // Светодиод связи
#define PIN_INPUT_LED  6                              // Светодиод включенного датчика
#define PIN_MODE_LED  7                               // Желтый светодиод режима
#define PIN_BUTTON  8                                 // Кнопка локального управления
#define PIN_SENSOR 2                                  // Датчик
#define PIN_RELAY 3                                   // Реле

#define NO_LINK_REBOOT_TIMEOUT 10.0                   // Время после которого при отсутствии связи со всеми устройствами устройство автоматически перезагрузится (секунды, float)
#define BUTTON_SHORT_PRESS_TIME 100.0                 // Время антидребезга для короткого нажатия кнопки (мс)
#define BUTTON_LONG_PRESS_TIME 1000.0                 // Время долгого нажатия кнопки (мс)
#define MODE_LED_SPEED 150.0                          // Время одного временного слота мигания диода режима, в течении которого он может быть включен или выключен (мс)

// Название этого устройства для вывода в отладочный интерфейс
#define DEVICE_TYPE_NAME "Устройство обработки датчика и коммутации нагрузки."

// Глобальные переменные ---------------------------------------------------------------------------------------------------------------------------------------------------------------------------
int responsesCounter = 0;
bool relayOn = false;                                 // Реле включено (постоянно или в режиме мигания, в случае мигания в конкретный момент может быть потушено)
bool relayFlashingOn = false;                         // Горение реле в мигающем режиме

// Функции -----------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------
// Вывод текущего режима в serial
void PrintCurrentMode() {
  PRINT("Режим изменен на ");
  switch (mode) {
    case unknown:
      PRINT("неизвестный");
      break;
    case online:
      PRINT("онлайн");
      break;
    case offlineOn:
      PRINT("автономный: вкл по датчику");
      break;
    case offlineOff:
      PRINT("автономный: выкл по датчику");
      break;
    case offlineSwitch:
      PRINT("автономный: перекл по датчику");
      break;
    case offlineFlash:
      PRINT("автономный: мигание по датчику");
      break;
    case off:
      PRINT("без автоматики");
      break;
  }
  PRINTL(".");
}

// Действия при запуске ----------------------------------------------------------------------------------------------------------------------------------------------------------------------------
void setup(void)
{
  // Конфигурация пинов
  pinMode(PIN_BUTTON,INPUT_PULLUP);
  pinMode(PIN_INPUT_LED, OUTPUT);
  digitalWrite(PIN_INPUT_LED, false);
  pinMode(PIN_MODE_LED, OUTPUT);
  pinMode(PIN_SENSOR, INPUT);
  pinMode(PIN_RELAY, OUTPUT);

  // Инициализация общего для всех модулей аппаратного обеспечения
  CommonHardwareInit(DEVICE_TYPE_NAME,PIN_RUN_LED,PIN_LINK_LED,PIN_RADIO_CE,PIN_RADIO_CS,deviceID,deviceChannel);

  // Обнуление неиспользуемых частей сообщения
  telegram.data2 = 0;

  // Начальное состояние реле
  relayOn = EEPROM.read(EepromAddr::relayState);       // Восстановить из EEPROM
  digitalWrite(PIN_RELAY, RELAY_SIGNAL_TYPE relayOn);
}

// Главный цикл ------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------
void loop(void)
{
  // ***************************
  // Определение сработки датчика
  // ***************************

  bool _sensorState = digitalRead(PIN_SENSOR);
  if (sensorTypeNc) _sensorState = !_sensorState;       // Датчик НЗ

  // Определение факта сработки датчика
  // sensorStateFlag включается когда срабатывает датчик, а отключается через время debounceDelay в течении которого датчик должен быть непрерывно не в сработке
  // Если режим онлайн - то к условиям ее отключения добавляется условие успешной отправки responsesCounter сообщений о сработке (оба условия должны быть выполнены)
  static bool sensorStateFlag = false;
  if (_sensorState) { 
    // Флаг сработки устанавливается при сработке и сбрасывается только после окончания сработки и послеющей успешной отправки необходимого количества сообщений о сработки
    sensorStateFlag = true;
    digitalWrite(PIN_INPUT_LED, true);                  // Индикация сработки датчика
  }

  // ***************************
  // Формирование ответной ACK Payload телеграммы
  // ***************************

  // Data:    бит 0 - состояние датчика, бит 1 - состояние реле
  // Data 1:  текущий режим
  telegram.type = TelType::Reply;
  telegram.flag = TelFlag::Null;
  bool _relayState = digitalRead(PIN_RELAY);
  telegram.data = PackBits(0,0,0,0,0,0,_relayState,sensorStateFlag);
  telegram.data1 = (byte)mode;
  // Сжать телеграмму
  unsigned long _compressedFullTelegram = CompressFullTelegram(telegram);
  // Отправить сжатую - записать телеметрию в трубу 1, открытую для чтения по адресу deviceID
  radio.writeAckPayload(1, &_compressedFullTelegram, sizeof(_compressedFullTelegram));

  // Таймер антидребезга датчика
  static TonTimer sensorDebounceTimer;
  sensorDebounceTimer.Parameters(sensorStateFlag && !_sensorState,(float)debounceDelay,TimeFormat::Miliseconds);

  // ***************************
  // Прием передача телеграмм
  // ***************************

  linkOk = false;
  if (radio.available()) {
    if (debugInfoToSerial) {
      Serial.println(F("Получены новые данные по радиосвязи."));
      Serial.println(F("Предыдущий отправленный ACKPayload:"));
      PrintTelegramToSerial(telegram);
    }
    unsigned int _compressedSimpleTelegram = 0;
    radio.read(&_compressedSimpleTelegram, sizeof(_compressedSimpleTelegram));     // Прочитать полученные байты в _compressedSimpleTelegram
    telegram = DecompressSimpleTelegram(_compressedSimpleTelegram);
    linkOk = true;
    if (telegram.type == TelType::CombinedSetMode) {
      // Получена команда установки режима работы
      if (telegram.data > (byte)unknown && telegram.data <= (byte)off) {
        // Значение режима допустимо
        mode = (Mode::Mode)telegram.data;                           // Сменить режим
        EEPROM.update(EepromAddr::combinedModuleMode, (byte)mode);  // Сохранить режим в EEPROM
      }
      if (debugInfoToSerial) {
        Serial.println(F("Получена команда установки режима работы."));
        PrintTelegramToSerial(telegram);
      }
    }
    else {
      // Получена команда управления выходом / опроса входа
      if (debugInfoToSerial) {
          Serial.println(F("Получена команда опроса / управления."));
          PrintTelegramToSerial(telegram);
      }
      if (mode==online) {
        digitalWrite(PIN_RELAY, bitRead(RELAY_SIGNAL_TYPE telegram.data,0));
        // После того как датчик уже перестал быть в сработке - инкрементируем счетчик задержки сброса сообщения об отправке каждую успешную отправку
        if (!_sensorState) responsesCounter++;
      }
    }
  }

  // ***************************
  // Фронт изменения режима
  // ***************************

  static Mode::Mode _prevMode = unknown;
  if (mode != _prevMode) {
    PrintCurrentMode();                                  // Вывод нового режима в serial
    relayFlashingOn = false;                             // Сброс текущего состояния реле в мигающем режиме
    // Изменение состояния реле в момент включения некоторых режимов
    if (mode == offlineOn) relayOn = false;              // При переходе в оффлайн режим задержки включения - выключить реле
    if (mode == offlineFlash) relayOn = false;           // При переходе в оффлайн режим мигания - выключить реле
    if (mode == offlineOff) relayOn = true;              // При переходе в оффлайн режим задержки выключения - включить реле
  }
  _prevMode = mode;

  // ***************************
  // Оффлайн режимы
  // ***************************

  static bool sensorTrg = false;                         // Детекция фронта сработки датчика
  if (mode != online && mode != off) {

    // Включение/отключение
    if (sensorStateFlag && !sensorTrg) {
      // Фронт когда датчик сработал
      if (mode == offlineOn) relayOn = true;
      if (mode == offlineOff) relayOn = false;
      if (mode == offlineSwitch) relayOn = !relayOn;
      if (mode == offlineFlash) relayOn = true;
    }

    // offlineFlash: мигающий режим
    static TonTimer offlineFlashTimer;                    // Таймер мигания в режиме offlineFlash
    static bool offlineFlashTimerReset = false;           // Сброс таймера когда он досчитал
    offlineFlashTimer.Parameters(mode == offlineFlash && relayOn && !offlineFlashTimerReset,(float)offlineFlashTime,TimeFormat::Miliseconds); // Таймер работает когда активен режим мигания и реле включено (в мигающем режиме)
    offlineFlashTimerReset = false;                       // Сброс флага сброса после того как он был считан таймером
    if (offlineFlashTimer.Q()) {
      // Таймер досчитал - переключить состояние реле
      relayFlashingOn = !relayFlashingOn;                 // Переключить текущее состояние реле
      offlineFlashTimerReset = true;                      // Сброс таймера
    }

    // offlineOn / offlineOff / offlineFlash: таймер задержки вкл/выкл после сработки датчика 
    if ((mode == offlineOn) || (mode == offlineOff) || (mode == offlineFlash)) {
      static TonTimer offlineOnOffDelayTimer;
      bool _delay = relayOn;                                  // В режиме включения и мигания таймер работает когда реле включено
      if (mode == offlineOff) _delay = !_delay;               // В режиме отключения таймер работает когда реле выключено
      // Таймер начинает считать только после того как датчик перестал срабатывать
      offlineOnOffDelayTimer.Parameters(_delay && !_sensorState,(float)offlineOnOffDelay,TimeFormat::Seconds);
      if (offlineOnOffDelayTimer.Q()) relayOn = !relayOn;     // Таймер досчитал
    }
  }
  sensorTrg = sensorStateFlag;

  // ***************************
  // Оффлайн режимы и режим без автоматики: управление реле
  // ***************************

  if (mode!=online) {
    if (mode != offlineFlash)
      digitalWrite(PIN_RELAY,RELAY_SIGNAL_TYPE relayOn);
    else
      digitalWrite(PIN_RELAY,RELAY_SIGNAL_TYPE relayOn && relayFlashingOn); // В режиме мигания реле включается только когда когда в текущей фазе мигания должно гореть
  }

  // ***************************
  // Сброс sensorStateFlag (в режимах не онлайн условие о необходимости отправки пакетов игнорируется)
  // ***************************

  if (((responsesCounter >= responsesNumber) || mode != online) && (sensorDebounceTimer.Q())) {
    // После окончания сработки датчика прошло необходимое количество успешных отправок о сработке, но при этом не менее времени задержки антидребезга
    sensorStateFlag = false;                              // Сбросить sensorStateFlag
    digitalWrite(PIN_INPUT_LED, false);                   // Погасить индикацию необходимости отправки сработки после успешной отправки требуемого числа ответов
    responsesCounter = 0;
  }

  // ***************************
  // Обработка кнопки
  // ***************************

  bool _btnPressed = !digitalRead(PIN_BUTTON);
  static bool btnTrg = true;
  static TonTimer btnShortTimer;
  static TonTimer btnLongTimer;
  // Момент отпускания кнопки
  if (!_btnPressed && btnTrg) {
    if (btnLongTimer.Q()) {
      // Кнопку держали долго - переключить режим на следующий по кругу
      if (mode==off) mode=online; else mode = (Mode::Mode)((byte)mode + 1);
      EEPROM.update(EepromAddr::combinedModuleMode, (byte)mode);  // Сохранить режим в EEPROM
    }
    else if (btnShortTimer.Q()) {
      // Кнопку не держали долго, но достаточно для короткого нажатия
      if (mode==off) {
        // Режим без автоматики - изменить состояние реле на противоположное
        relayOn = !relayOn;
      }
    }
  }
  btnShortTimer.Parameters(_btnPressed,BUTTON_SHORT_PRESS_TIME,TimeFormat::Miliseconds);
  btnLongTimer.Parameters(_btnPressed,BUTTON_LONG_PRESS_TIME,TimeFormat::Miliseconds);
  btnTrg = _btnPressed;

  // ****************************
  // Работа желтого диода индикации режима
  // ***************************

  /* Описание:
  - диод не горит: режим в составе системы
  - диод мигает единожды: включение по датчику
  - диод мигает дважды: выключение по датчику
  - диод мигает трижды: смена состояния по датчику
  - диод мигает четырежды: мигание по датчику
  - диод горит постоянно: автоматика выкл
  */
  static byte modeLedTimeSlot = 0;   // Текущий временной слот для горения / потухания диода в режимах оффлайн
  bool _modeLed = false;
  if (mode==online) {
    // Режим онлайн - диод вообще не горит
    _modeLed = false;
  }
  else if (mode==off) {
    // Режим без автоматики - диод постоянно горит
    _modeLed = true;
  }
  else {
    // Режимы оффлайн - диод моргает определенное количество раз
    switch (modeLedTimeSlot) {
    case 0:
      _modeLed = true;  // Первое мигание всегда
      break;
    case 1:
      _modeLed = false; // После включения всегда выключение
      break;
    case 2:
      if (mode == offlineOff || mode == offlineSwitch || mode == offlineFlash ) _modeLed = true; else _modeLed = false;
      break;
    case 3:
      _modeLed = false;
      break;
    case 4:
      if (mode == offlineSwitch || mode == offlineFlash) _modeLed = true; else _modeLed = false;
      break;
    case 5:
      _modeLed = false;
      break;
    case 6:
      if (mode == offlineFlash) _modeLed = true; else _modeLed = false;
      break;
    case 7:
      _modeLed = false;
      break;
    case 8:
      _modeLed = false;
      break;
    case 9:
      _modeLed = false;
      break;
    default:
      modeLedTimeSlot = 0;
      break;
    }
  }
  digitalWrite(PIN_MODE_LED,_modeLed);
  // Переключение временных окон для мигания
  static TonTimer modeLedTimeSlotTimer;
  static byte modeLedTimeSlotPrev = 0;  // Предыдущий (триггер изменения) временной слот
  modeLedTimeSlotTimer.Parameters(modeLedTimeSlot==modeLedTimeSlotPrev,MODE_LED_SPEED,TimeFormat::Miliseconds);
  modeLedTimeSlotPrev = modeLedTimeSlot;
  if (modeLedTimeSlotTimer.Q()) modeLedTimeSlot++;

  // ***************************
  // Сохранение состояния реле в EEPROM
  // ***************************

  EEPROM.update(EepromAddr::relayState, relayOn);

  // ****************************
  // Включение перезагрузки по таймауту при отсутствии связи с мастер-модулем даже в режимах не онлайн если мастер-модуль появлялся в сети за время текущей работы
  // ***************************

  static bool masterWasOnline = false;  // Флаг того, что мастер-модуль был в сети
  if (linkOk) {
    // Связь с мастер-модулем есть - теперь если она пропадет перезагрузка будет выполнена даже не в онлайн-режимах
    masterWasOnline = true;
  }
  bool _rebootCondition = !linkOk && (mode == online || masterWasOnline);

  // ***************************
  // Общий код для главного цикла для всех модулей (перезагрузка по отсутствию связи ТОЛЬКО в режиме онлайн!)
  // ***************************

  CommonMainLoop(PIN_LINK_LED,_rebootCondition,NO_LINK_REBOOT_TIMEOUT);
}
