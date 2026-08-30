// Модуль датчиков / входных сигналов

// Библиотеки ---------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------
#define MODULE_WITH_SENSOR                            // Подключает параметры для модулей, у которых есть датчики
#include <CommonIncludes.h>

// Настройки ---------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------

// Сетевые настройки
byte deviceChannel = 90;                              // Частотный канал (допустимы 0-125)
byte deviceID = 1;                                    // ID устройства (от 1 до ADDRESS_LENGTH-1, ID=0 - мастер. Используется как индекс в массиве address чтобы получить 5ти байтный адрес трубы)

// Расположение пинов
#define PIN_RADIO_CE 9                                // Пин CE радиомодуля
#define PIN_RADIO_CS 10                               // Пин CS радимодуля
#define PIN_RUN_LED   4                               // Светодиод "включен" (зажигается после успешной инициализации)
#define PIN_LINK_LED  5                               // Светодиод связи
#define PIN_SENSOR_LED  6                             // Светодиод включенного датчика
#define PIN_SENSOR 2                                  // Датчик

#define NO_LINK_REBOOT_TIMEOUT 10.0                   // Время после которого пр отсутствии связи со всеми устройствами устройство автоматически перезагрузится (секунды, float)

// Название этого устройства для вывода в отладочный интерфейс
#define DEVICE_TYPE_NAME "Устройство обработки датчиков и входных сигналов."

// Глобальные переменные ---------------------------------------------------------------------------------------------------------------------------------------------------------------------------
//Telegram prevTelegram = {0};

// Действия при запуске ----------------------------------------------------------------------------------------------------------------------------------------------------------------------------
void setup(void)
{
  // Конфигурация пинов
  pinMode(PIN_SENSOR, INPUT);
  pinMode(PIN_SENSOR_LED, OUTPUT);
  digitalWrite(PIN_SENSOR_LED, false);

  // Инициализация общего для всех модулей аппаратного обеспечения
  CommonHardwareInit(DEVICE_TYPE_NAME,PIN_RUN_LED,PIN_LINK_LED,PIN_RADIO_CE,PIN_RADIO_CS,deviceID,deviceChannel);

  // Обнуление неиспользуемых частей сообщения
  telegram.data1 = 0;
	telegram.data2 = 0;
}

// Главный цикл ------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------
void loop(void)
{
  // Определение сработки датчика с учетом его типа контакта
  bool _state = digitalRead(PIN_SENSOR);
  if (sensorTypeNc) _state = !_state;                   // Датчик НЗ

  // Определение факта сработки датчика
  static bool stateFlag = false;
  if (_state) { 
    // Флаг сработки устанавливается при сработке и сбрасывается только после окончания сработки и послеющей успешной отправки необходимого количества сообщений о сработки
    stateFlag = true;
    digitalWrite(PIN_SENSOR_LED, true);                  // Индикация не переданной сработки датчика
  }

  // Формирование ответной ACK Payload телеграммы
  // telegram.type = TelType::Reply;
  telegram.type = TelType::Reply;
  telegram.flag = TelFlag::Null;
  telegram.data = stateFlag;
  // if (telegram != prevTelegram) {
  //   // Передаваемый ответ изменился
  //   (telegram.data2 == 255) ? telegram.data2 : telegram.data2++;  // Инкрементировать data2
  // }
  //prevTelegram = telegram;
  // Сжать телеграмму
  unsigned int _compressedTelegram = CompressSimpleTelegram(telegram);
  // Отправить сжатую - записать телеметрию в трубу 1, открытую для чтения по адресу deviceID
  radio.writeAckPayload(1, &_compressedTelegram, sizeof(_compressedTelegram));

  // Таймер антидребезга датчика
  static TonTimer debounceTimer;
  debounceTimer.Parameters(stateFlag && !_state,(float)debounceDelay,TimeFormat::Miliseconds);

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
    // Успешная отправка состояния
    linkOk = true;
    static int responsesCounter = 0;
    // После того как датчик уже перестал быть в сработке - инкрементируем счетчик задержки сброса сообщения об отправке каждую успешную отправку
    if (!_state) responsesCounter++;
    if ((responsesCounter >= responsesNumber) && (debounceTimer.Q())) {
      // После окончания сработки датчика прошло необходимое количество успешных отправок о сработке, но при этом не менее времени задержки антидребезга
      stateFlag = false;                              // Сбросить stateFlag
      digitalWrite(PIN_SENSOR_LED, false);            // Погасить индикацию необходимости отправки сработки после успешной отправки требуемого числа ответов
      responsesCounter = 0;
    }
    if (debugInfoToSerial) {
      Serial.println(F("Получена команда чтения входов."));
      PrintTelegramToSerial(telegram);
    }
  }

  // Общий код для главного цикла для всех модулей
  CommonMainLoop(PIN_LINK_LED,!linkOk,NO_LINK_REBOOT_TIMEOUT);
}
