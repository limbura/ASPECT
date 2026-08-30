// Релейный модуль

// Библиотеки ---------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------
#include <CommonIncludes.h>

// Настройки ---------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------

// Инверсия пинов (! если реле включается землей, удалить ! если 5V)
#define RELAY_SIGNAL_TYPE  //!

// Сетевые настройки
byte deviceChannel = 90;                              // Частотный канал (допустимы 0-125)
byte deviceID = 1;                                    // ID устройства (от 1 до ADDRESS_LENGTH-1, ID=0 - мастер. Используется как индекс в массиве address чтобы получить 5ти байтный адрес трубы)

// Расположение пинов
#define PIN_RADIO_CE 9                                // Пин CE радиомодуля
#define PIN_RADIO_CS 10                               // Пин CS радимодуля
#define PIN_RUN_LED   4                               // Пин светодиода "включен" (зажигается после успешной инициализации)
#define PIN_LINK_LED  5                               // Светодиод связи
#define PIN_RELAY_LED  6                              // Светодиод включенного реле
#define PIN_RELAY 2                                   // Реле

#define NO_LINK_REBOOT_TIMEOUT 10.0                   // Время после которого пр отсутствии связи со всеми устройствами устройство автоматически перезагрузится (секунды, float)

// Название этого устройства для вывода в отладочный интерфейс
#define DEVICE_TYPE_NAME "Устройство коммутации нагрузок."

// Действия при запуске ----------------------------------------------------------------------------------------------------------------------------------------------------------------------------
void setup(void)
{
  // Конфигурация пинов
  pinMode(PIN_RELAY, OUTPUT);
  digitalWrite(PIN_RELAY, RELAY_SIGNAL_TYPE false);
  pinMode(PIN_RELAY_LED, OUTPUT);
  digitalWrite(PIN_RELAY_LED, false);

  // Инициализация общего для всех модулей аппаратного обеспечения
  CommonHardwareInit(DEVICE_TYPE_NAME,PIN_RUN_LED,PIN_LINK_LED,PIN_RADIO_CE,PIN_RADIO_CS,deviceID,deviceChannel);

  // Обнуление неиспользуемых частей сообщения
  telegram.data1 = 0;
	telegram.data2 = 0;
}

// Главный цикл ------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------
void loop(void)
{
  // Запись фактического статуса выхода
  // telegram.type = TelType::Reply;
  telegram.type = TelType::Reply;
  telegram.flag = TelFlag::Null;
  telegram.data = digitalRead(PIN_RELAY);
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
    _compressedTelegram = 0;
    byte _size = radio.getDynamicPayloadSize();  // Определить кол-во полученных байт
    radio.read(&_compressedTelegram, _size);     // Прочитать полученные байты в _compressedTelegram
    telegram = DecompressSimpleTelegram(_compressedTelegram);
    linkOk = true;
    if (debugInfoToSerial) {
      Serial.println(F("Получена команда управления выходами."));
      PrintTelegramToSerial(telegram);
    }
    digitalWrite(PIN_RELAY, bitRead(RELAY_SIGNAL_TYPE telegram.data,0));
    digitalWrite(PIN_RELAY_LED, bitRead(RELAY_SIGNAL_TYPE telegram.data,0));  // Светодиод включенного реле
  }

  // Общий код для главного цикла для всех модулей
  CommonMainLoop(PIN_LINK_LED,!linkOk,NO_LINK_REBOOT_TIMEOUT);
}
