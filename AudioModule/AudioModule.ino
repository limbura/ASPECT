// Аудио модуль

// SD карта должна быть в FAT32, треки в формате mp3 точно работают (вроде wav тоже поддерживаются, но надо читать мануал и проверять)
// Файлы и папки должны начинаться с цифр. Конкретику см. в описании функций - некоторые названия должны состоять из двух цифр, некоторые трех, некоторых четырех
// 01, 001, 0001 является треком/папкой с номером "1". 15, 015 соответственно 15
// Также есть ограничение на количество папок и треков в папках - см. описание конкретных функций
// После цифр можно поставить пробел и затем писать любые символы для описания папки/трека, они не влияют на работу. Например 001 ХРЕНОТЕНЬ.mp3

#define AUDIO_MODULE

// Библиотеки ---------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------

#include <DFRobotDFPlayerMini.h>
#include <SoftwareSerial.h>
#include <CommonIncludes.h>

// Настройки ---------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------

// Сетевые настройки
byte deviceChannel = 90;                             // Частотный канал (допустимы 0-125)
byte deviceID = 19;                                  // ID устройства (от 1 до ADDRESS_LENGTH-1, ID=0 - мастер. Используется как индекс в массиве address чтобы получить 5ти байтный адрес трубы)

// Настройки расположения пинов
#define PIN_RADIO_CE 9                               // Пин CE радиомодуля
#define PIN_RADIO_CS 10                              // Пин CS радимодуля
#define PIN_AUDIO_RX  2                              // Софтверный Serial / UART для плеера (2)
#define PIN_AUDIO_TX  3                              // Софтверный Serial / UART для плеера (3)
#define PIN_RUN_LED   4                              // Cветодиод "включен" (зажигается после успешной инициализации)
#define PIN_LINK_LED  5                              // Светодиод связи

#define NO_LINK_REBOOT_TIMEOUT 10.0                  // Время после которого пр отсутствии связи со всеми устройствами устройство автоматически перезагрузится (секунды, float)

// Название этого устройства для вывода в отладочный интерфейс
#define DEVICE_TYPE_NAME "Устройство воспроизведения звука."

// Глобальные переменные ---------------------------------------------------------------------------------------------------------------------------------------------------------------------------
SoftwareSerial audioSerial(PIN_AUDIO_RX, PIN_AUDIO_TX);   // Софтовый UART для аудио плеера
DFRobotDFPlayerMini audio;                                // Аудиоплеер
Telegram telegramIn, telegramOut;                         // Сообщения по радиосвязи

// Функции -----------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------

// Диагностика аудио в serial
void printDetail(uint8_t type, int value) {
  switch (type) {
    case TimeOut:
      Serial.println(F("Таймаут."));
      break;
    case WrongStack:
      Serial.println(F("Stack Wrong."));
      break;
    case DFPlayerCardInserted:
      Serial.println(F("Вставлена карта памяти."));
      break;
    case DFPlayerCardRemoved:
      Serial.println(F("Вытащена карта памяти."));
      break;
    case DFPlayerCardOnline:
      Serial.println(F("Карта памяти онлайн."));
      break;
    case DFPlayerUSBInserted:
      Serial.println("Вставлен USB-накопитель.");
      break;
    case DFPlayerUSBRemoved:
      Serial.println("Вытащен USB-накопитель.");
      break;
    case DFPlayerPlayFinished:
      Serial.print(F("Трек номер: "));
      Serial.print(value);
      Serial.println(F(" воспроизведение завершено."));
      break;
    case DFPlayerError:
      Serial.print(F("Ошибка: "));
      switch (value) {
        case Busy:
          Serial.println(F("карта памяти не обнаружена."));
          break;
        case Sleeping:
          Serial.println(F("спящий режим."));
          break;
        case SerialWrongStack:
          Serial.println(F("get Wrong Stack."));
          break;
        case CheckSumNotMatch:
          Serial.println(F("check Sum Not Match."));
          break;
        case FileIndexOut:
          Serial.println(F("индекс файла за пределами возможных значений."));
          break;
        case FileMismatch:
          Serial.println(F("файл не найден."));
          break;
        case Advertise:
          Serial.println(F("в прерывании воспроизведения вставкой."));
          break;
        default:
          break;
      }
      break;
    default:
      break;
  }
}

// Действия при запуске ----------------------------------------------------------------------------------------------------------------------------------------------------------------------------
void setup(void) {
  // Инициализация Serial
  SerialInit(DEVICE_TYPE_NAME);

  // DF Player
  audioSerial.begin(9600);                          // Софтверный UART для общения с плеером, работает на 9600 в примерах, скорость оставлена без изменений
  Serial.println(F("Инициализация DFPlayer... Может идти 3-5 секунд."));
  while (!audio.begin(audioSerial, true, true)) {   // Инициализация плеера, isACK = true, doReset = true
    Serial.println(F("Ошибка инициализации:"));
    Serial.println(F("1. Проверь соединение плеера и Arduino."));
    Serial.println(F("2. Проверь, вставлена ли SD-карта."));
    Serial.println(F("Новая попытка..."));
    ENTER;
    delay(1000);
    audioSerial.begin(9600);                        // Переинициализация софтверного UART
  }
  Serial.println();
  audio.volume(volume);
  audio.setTimeOut(500);                         // Set serial communictaion time out 500ms
  audio.outputSetting(false, 0);                 // Отключить встроенный усилитель для экономии энергии и снижении помех т.к. используется не динамик, а AUX
  audio.enableDAC();                             // Включить ЦАП для использования выхода AUX (по умолчанию вкл, на на всякий случай)
  audio.outputDevice(DFPLAYER_DEVICE_SD);        // Источник - SD-карта

  // telegramOut.type = TelType::Reply;          // Исходящие сообщения всегда одинаковые кроме флага
  telegramOut.type = TelType::Reply;
  telegramOut.data = 0;
  telegram.data1 = 0;
	telegram.data2 = 0;

  // Инициализация общего для всех модулей аппаратного обеспечения
  OtherInit(PIN_RUN_LED,PIN_LINK_LED,PIN_RADIO_CE,PIN_RADIO_CS,deviceID,deviceChannel);

/* Примеры команд DFPlayer
  //----Set different EQ----
  //  myDFPlayer.EQ(DFPLAYER_EQ_NORMAL);
  //  myDFPlayer.EQ(DFPLAYER_EQ_POP);
  //  myDFPlayer.EQ(DFPLAYER_EQ_ROCK);
  //  myDFPlayer.EQ(DFPLAYER_EQ_JAZZ);
  //  myDFPlayer.EQ(DFPLAYER_EQ_CLASSIC);
  //  myDFPlayer.EQ(DFPLAYER_EQ_BASS);

  //----Set device we use SD as default----
  //  myDFPlayer.outputDevice(DFPLAYER_DEVICE_U_DISK);
  //  myDFPlayer.outputDevice(DFPLAYER_DEVICE_SD);
  //  myDFPlayer.outputDevice(DFPLAYER_DEVICE_AUX);
  //  myDFPlayer.outputDevice(DFPLAYER_DEVICE_SLEEP);
  //  myDFPlayer.outputDevice(DFPLAYER_DEVICE_FLASH);

  //----Mp3 control----
  //  myDFPlayer.sleep();     //sleep
  //  myDFPlayer.reset();     //Reset the module
  //  myDFPlayer.enableDAC();  //Enable On-chip DAC
  //  myDFPlayer.disableDAC();  //Disable On-chip DAC
  //  myDFPlayer.outputSetting(true, 15); //output setting, enable the output and set the gain to 15
*/
}

// TODO:
// sleep когда не воспроизводится ничего

// Главный цикл ----------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------
void loop(void) {
  // Запись фактического статуса плеера (0 - воспроизведение остановлено, 1 - воспроизведение идет)
  bool _isPlaying = bitRead(audio.readState(),0);    // readState выводит какой-то недокументированный набор битов. Статус вопроизведения там - это 0й бит, определено опытным путем
  if (_isPlaying) {
    telegramOut.flag = TelFlag::AudioStatePlaying;
  } else {
    telegramOut.flag = TelFlag::AudioStateStopped;
  }
  // Запись текущей требуемой громкости
  telegramOut.data = volume;

  // Сжать телеграмму
  unsigned int _compressedSimpleTelegram = CompressSimpleTelegram(telegramOut);
  // Отправить сжатую - записать телеметрию в трубу 1, открытую для чтения по адресу deviceID
  radio.writeAckPayload(1, &_compressedSimpleTelegram, sizeof(_compressedSimpleTelegram));

  // Обработка полученных команд
  linkOk = false;
  if (radio.available()) {
    //byte _size = radio.getDynamicPayloadSize();  // Определить кол-во полученных байт
    unsigned long _compressedFullTelegram = 0;
    radio.read(&_compressedFullTelegram, sizeof(_compressedFullTelegram)); // Прочитать полученные байты в _compressedFullTelegram
    telegramIn = DecompressFullTelegram(_compressedFullTelegram);
    static Telegram prevTelegramIn;             // Предыдущее полученное сообщение
    linkOk = true;
    // if (debugInfoToSerial) {
    //   PRINTL("Получено сообщение, отправлен ASK:");
    //   PrintTelegramToSerial(telegramOut);
    //   PRINTL_DATA(_compressedSimpleTelegram);
    // }
    if (telegramIn != prevTelegramIn) {
      // Получено сообщение, отличающееся от предыдущего
      // Если команда невозможная - она просто игнорируется (вероятно искажение данных при передачи, следующая придет нормальной)
      if (debugInfoToSerial) {
        PRINTL("Новая команда получена.");
      }
      switch (telegramIn.type) {
        case TelType::AudioPlayTrack:
          // Воспроизведения трека в папке
          if (telegramIn.flag == TelFlag::AudioOnce) {
            // Однократное воспроизведение трека и остановка. OK, но 66 например говорит File Index Out of Bound
            audio.stop();
            audio.disableLoopAll();
            audio.disableLoop();
            //audio.play(telegramIn.data);
            audio.playFolder(telegramIn.data,telegramIn.data1);
            if (debugInfoToSerial) {
              Serial.println(F("Однократное воспроизведение трека."));
            }
          }
          else if (telegramIn.flag == TelFlag::AudioLoop) {
            // Постоянный повтор трека. OK
            audio.stop();
            audio.disableLoopAll();
            //audio.loop(telegramIn.data);
            audio.playFolder(telegramIn.data,telegramIn.data1);
            audio.enableLoop();
            if (debugInfoToSerial) {
              Serial.println(F("Воспроизведение трека на повторе."));
            }
          }
          break;
        case TelType::AudioLoopAll:
          // Воспроизведение всех треков на карте памяти подряд по кругу. ОК
          audio.stop();
          audio.disableLoop();
          audio.play(1);
          audio.enableLoopAll();
          if (debugInfoToSerial) {
            Serial.println(F("Выполнена полученная команда воспроизведения всех треков подряд на повторе."));
          }
          break;
        case TelType::AudioLoopFolder:
          // Воспроизведения папки (в алфавитном порядке) подряд по кругу. OK
          audio.stop();
          audio.disableLoopAll();
          audio.disableLoop();
          audio.loopFolder(telegramIn.data);      // Папки 01-99, файлы 001-255
          if (debugInfoToSerial) {
            Serial.println(F("Воспроизведение папки подряд на повторе."));
          }
          break;
        case TelType::AudioRandomAll:
          // Рандом по всем трекам на карте памяти. ОК
          audio.stop();
          audio.disableLoopAll();
          audio.disableLoop();
          audio.randomAll();
          if (debugInfoToSerial) {
            Serial.println(F("Воспроизведение всех треков в случайном порядке."));
          }
          break;
        case TelType::AudioStop:
          // Остановка воспроизведения
          audio.stop();
          audio.disableLoopAll();
          audio.disableLoop();
          if (debugInfoToSerial) {
            Serial.println(F("Остановка воспроизведения."));
          }
          break;
        case TelType::AudioPause:
          // Пауза воспроизводения
          audio.pause();
          if (debugInfoToSerial) {
            Serial.println(F("Пауза вопроизведения."));
          }
          break;
        case TelType::AudioPlay:
          // Возобновление воспроизведения после паузы
          audio.start();
          if (debugInfoToSerial) {
            Serial.println(F("Возобновление воспроизведения после паузы."));
          }
          break;
        case TelType::AudioAdvertise:
          // Команда прерывания воспроизведения коротким файлом 
          // Файл должен лежать в SD:/ADVERT/. Все файлы в папке должны называться 0001 комент.mp3 - 3000 комент.mp3 (т.е. из 4х цифр вначале)
          // Файл будет проигран только если в данный момент идет воспроизведение чего-то другого
          audio.advertise(telegramIn.data);
          if (debugInfoToSerial) {
            Serial.println(F("Выполнена полученная команда прерывания воспроизведения коротким файлом."));
          }
        case TelType::AudioSetVolume:
          // Команда установка громкости (от 1 до 30)
          if (telegramIn.data < 1) {
            volume = 1;
          }
          else if (telegramIn.data > MAX_VOLUME) {
            volume = MAX_VOLUME;
          }
          else {
            volume = telegramIn.data;
          }
          audio.volume(volume);
          EEPROM.update(EepromAddr::audioModuleVolume,(byte)volume);
          if (debugInfoToSerial) {
            Serial.print(F("Задана громкость: "));
            PRINTL_DATA(volume);
          }
      }
      prevTelegramIn = telegramIn;  // Запись текущего обработанного сообщения
    }
  }

  // Диагностика аудио в serial
  if (/*audio.available() && */debugInfoToSerial) {
    printDetail(audio.readType(), audio.read());  //Print the detail message from DFPlayer to handle different errors and states.
  }

  // Общий код для главного цикла для всех модулей
  CommonMainLoop(PIN_LINK_LED,!linkOk,NO_LINK_REBOOT_TIMEOUT);
}