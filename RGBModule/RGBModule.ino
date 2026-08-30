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

// Включенное состояние нагрузки
bool out = false;

// Действия при запуске ----------------------------------------------------------------------------------------------------------------------------------------------------------------------------
void setup(void)
{
  // Настройка частоты ШИМ на таймерах 1 и 2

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
  if (radio.available()) {
    if (debugInfoToSerial) {
      Serial.println(F("Получены новые данные по радиосвязи."));
      Serial.println(F("Предыдущий отправленный ACKPayload:"));
      PrintTelegramToSerial(telegram);
    }
    unsigned long _compressedFullTelegram = 0;
    radio.read(&_compressedFullTelegram, sizeof(_compressedFullTelegram));     // Прочитать полученные байты в _compressedTelegram
    telegram = DecompressFullTelegram(_compressedFullTelegram);
    linkOk = true;
    if (debugInfoToSerial) {
      Serial.println(F("Получена команда задания цвета:"));
      PrintTelegramToSerial(telegram);
    }
    // Установка ШИМ по каналам
    analogWrite(PIN_R,telegram.data);
    analogWrite(PIN_G,telegram.data1);
    analogWrite(PIN_B,telegram.data2);
    // Светодиод включенного выхода
    out = telegram.data || telegram.data1 || telegram.data2;
    digitalWrite(PIN_OUT_LED,out);
  }

  // Общий код для главного цикла для всех модулей
  CommonMainLoop(PIN_LINK_LED,!linkOk,NO_LINK_REBOOT_TIMEOUT);
}
