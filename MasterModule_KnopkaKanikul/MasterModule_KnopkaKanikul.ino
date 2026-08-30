// Центральный модуль

#define MASTER_MODULE
#define SIMPLE_CONF									// Отключает компиляцию части настроек ConfViaSerial для экономии памяти

// Библиотеки ---------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------
#include <CommonIncludes.h>
#include <Modules.h>

// Настройки ---------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------

// Сетевые настройки
byte deviceChannel = 90;                            // Частотный канал (допустимы 0-125)
byte deviceID = MASTER_DEVICE_ID;                   // ID устройства (от 1 до ADDRESS_LENGTH-1, ID=0 - мастер. Используется как индекс в массиве address чтобы получить 5ти байтный адрес трубы

// Настройки расположения пинов
#define PIN_RADIO_CE 9                              // Пин CE радиомодуля
#define PIN_RADIO_CS 10                             // Пин CS радимодуля
#define PIN_RUN_LED   4                             // Светодиод "включен" (зажигается после успешной инициализации)
#define PIN_LINK_LED  5                             // Светодиод связи
#define PIN_WHITE_LED  6
#define PIN_YELLOW_LED 2
#define PIN_RED_LED    3

// Устройства-слейвы
// RemControlModule rc1(1,&radio);
// RemControlModule rc2(2,&radio);
// RemControlModule rc3(3,&radio);
// RemControlModule rc4(4,&radio);
// OutputModule relay5(5,&radio);
// OutputModule relay6(6,&radio);
// OutputModule relay7(7,&radio);
// OutputModule relay8(8,&radio);
// OutputModule relay9(9,&radio);
//OutputModule relay10(10,&radio);
// OutputModule relay11(11,&radio);
// OutputModule relay12(12,&radio);
// OutputModule relay13(13,&radio);
// OutputModule relay14(14,&radio);
// AudioModule audio15(15,&radio);
// AudioModule audio16(16,&radio);
// AudioModule audio17(17,&radio);
AudioModule audio18(18,&radio);
// AudioModule audio19(19,&radio);
// SensorModule sensor20(20,&radio);
// SensorModule sensor21(21,&radio);
// SensorModule sensor22(22,&radio);
// SensorModule sensor23(23,&radio);
// SensorModule sensor24(24,&radio);
// SensorModule sensor25Ac(25,&radio);
// SensorModule sensor26Ac(26,&radio);
// SensorModule sensor27Dc(27,&radio);
// SensorModule sensor28Dc(28,&radio);
SensorModule sensor29Dc(29,&radio);
// RGBModule rgb30(30,&radio);
// RGBModule rgb31(31,&radio);
// RGBModule rgb32(32,&radio);
// RGBModule rgb33(33,&radio);
// RGBModule rgb34(34,&radio);
// CombinedModule comb40(40,&radio);
// CombinedModule comb41(41,&radio);

#define STATISTICS_PERIOD 3.0                       // Период вывода в Serial диагностической информации по работе системы (секунды, float)
#define COMMUNICATION_PERIOD 500.0                	// Период сеансов связи с устройствами (мкс, float). Время между связью с одним устройством и связью со следующим. Один сеанс - одно устройство. (стабильное значение 1000.0)
#define NO_LINK_REBOOT_TIMEOUT 7.0                  // Время после которого пр отсутствии связи со всеми устройствами устройство автоматически перезагрузится (секунды, float)

// Название этого устройства для вывода в отладочный интерфейс
#define DEVICE_TYPE_NAME "Центральное устройство управления."

bool noLink = false;                                 	 // Нет связи ни с одним модулем: красный диод, перезагрузка по таймауту
bool safetyRebootCondition = false;						 // Регулярная перезагрузка по таймеру для защиты от зависаний
// byte step = 0;										 // Шаг данжа
// byte pers = 0;										 // Выбранный персонаж
// bool manMode = false;								 // Ручной режим
// bool sensorOffMode = false;							 // Режим работы без датчиков
// byte trackNumber = 1;								 // Текущий номер воспроизводимого трека шепота

// Треки и папки на аудио
#define A_FOLDER_DEFAULT 1
#define A_TRACK_ALARM 1
// #define A_TRACK_NO_SCREAM 2

// #define EEPROM_ADDR_SENS_OFF 30
// #define EEPROM_ADDR_MAN_MODE 31
// #define EEPROM_ADDR_TR_NUMBER 32

// Время до выключения входного света после включения (сек)
// #define L_DELAY 10.0

// Кол-во треков в папке Катла (начиная с 1 счет идет)
// #define TRACK_NUMBER_MAX 15

// Функции -----------------------------------------------------------------------------------------------------------------------------------------------------------------------------------------
void PrintCommInfo(float linkRatio, unsigned int linkPacketCount) {
	// Выводит в Serial инфу по связи с устройством
		Serial.print(linkRatio);
		Serial.print(F(" %"));
		if (debugInfoToSerial) {
			PRINT(" (");
			Serial.print(linkPacketCount);
			Serial.print(" пакетов).");
		}
}

/*
void ChangeTrackNumer(byte &trackNumber) {
	trackNumber++;
	if ((trackNumber > TRACK_NUMBER_MAX) || (trackNumber < 1)) {
		trackNumber = 1;
	}
}*/

// Действия при запуске ----------------------------------------------------------------------------------------------------------------------------------------------------------------------------
void setup(void)
{
	// Конфигурация пинов
	pinMode(PIN_WHITE_LED, OUTPUT);
	pinMode(PIN_YELLOW_LED, OUTPUT);
	pinMode(PIN_RED_LED, OUTPUT);
	digitalWrite(PIN_WHITE_LED, false);
	digitalWrite(PIN_YELLOW_LED, false);
	digitalWrite(PIN_RED_LED, false);

	// Инициализация общего для всех модулей аппаратного обеспечения
	CommonHardwareInit(DEVICE_TYPE_NAME,
						PIN_RUN_LED,
						PIN_LINK_LED,
						PIN_RADIO_CE,
						PIN_RADIO_CS,
						deviceID,
						deviceChannel);

	// Режим командной строки по умолчанию - управление системой
	serialCmdMode = SerialCmdMode::control;

	// Загрузка состояния до перезагрузки
	// manMode = EEPROM.read(EEPROM_ADDR_MAN_MODE);
	// sensorOffMode = EEPROM.read(EEPROM_ADDR_SENS_OFF);
	// trackNumber = EEPROM.read(EEPROM_ADDR_TR_NUMBER);

	// Остановить воспроизведение
	audio18.Stop();
}

// Главный цикл -----------------------------------------------------------------------------------------------------------------------------------------------------------------------------------
void loop(void)
{
	// Привязка входов/выходов/аудио к модулям
	// #define relayLSmall relay8
	// #define relayLBig relay5
	// #define sensIn sensor25Ac
	// #define sensSound sensor26Ac
	// bool _sensIn = sensIn.TrgOn();
	// bool _sensSound = sensSound.TrgOn();
	// bool _btn = comb41.TrgSensorOn();
	// static bool lSmall = false;
	// static bool lBig = false;

	// Режим работы без датчиков: игнорирование датчиков
	// if (sensorOffMode) {
	// 	_sensIn = false;
	// 	_sensSound = false;
	// }

	// СБОР И ВЫВОД СТАТИСТИКИ В SERIAL
	#pragma region STATISTICS
	// Измерение среднего времени цикла
	static unsigned long cycleCounter = 0;   // Количество циклов для вычисления среднего времени цикла
	cycleCounter++;                          // Инкрементировать счетчик циклов каждый цикл

	// Периодическое вычисление и вывод статистики
	static bool diagnosticTimerReset = false;
	static TonTimer diagnosticTimer;
	diagnosticTimer.Parameters((!diagnosticTimerReset), STATISTICS_PERIOD, TimeFormat::Seconds);
	diagnosticTimerReset = false;
	if (diagnosticTimer.Q()) {
		diagnosticTimerReset = true;

		// Состояние связи с устройствами
		// linkOk = rc1.IsLinkOk() && 
		// 				relayLSmall.IsLinkOk() && 
		// 				relayLBig.IsLinkOk() && 
		// 				sensIn.IsLinkOk() && 
		// 				sensSound.IsLinkOk() && 
		// 				// relay9.IsLinkOk() && 
		// 				// relay10.IsLinkOk() &&
		// 				// audio15.IsLinkOk() && 
		// 				// audio16.IsLinkOk() && 
		// 				// audio17.IsLinkOk() && 
		// 				audio18.IsLinkOk() && 
		// 				// audio19.IsLinkOk();// && 
		// 				sensor25Ac.IsLinkOk() && 
		// 				sensor26Ac.IsLinkOk() &&
		// 				sensor27Dc.IsLinkOk() && 
		// 				sensor28Dc.IsLinkOk() && 
		// 				sensor29Dc.IsLinkOk();
		linkOk = audio18.IsLinkOk() && sensor29Dc.IsLinkOk();
		// noLink = !rc1.IsLinkOk() && 
		// 				!relay5.IsLinkOk() && 
		// 				!relay6.IsLinkOk() && 
		// 				!relay7.IsLinkOk() && 
		// 				!relay8.IsLinkOk() && 
		// 				!relay9.IsLinkOk() && 
		// 				//!relay10.IsLinkOk() &&
		// 				// audio15.IsLinkOk() && 
		// 				// audio16.IsLinkOk() && 
		// 				// audio17.IsLinkOk() && 
		// 				!audio18.IsLinkOk() && 
		// 				!audio19.IsLinkOk() && 
		// 				!sensor25Ac.IsLinkOk() && 
		// 				!sensor26Ac.IsLinkOk() &&
		// 				!sensor27Dc.IsLinkOk() && 
		// 				!sensor28Dc.IsLinkOk() && 
		// 				!sensor29Dc.IsLinkOk() &&
		// 				!rgb30.IsLinkOk() &&
		// 				!comb40.IsLinkOk();
		noLink = !audio18.IsLinkOk() && !sensor29Dc.IsLinkOk();

		// Управление красным светодиодом отсутствия связи со всеми модулями
		digitalWrite(PIN_RED_LED, noLink);

		Serial.println();

		// Инфа по системе
		// PRINT("Ручной режим:\t\t");
		// PRINTL_DATA(manMode);
		// PRINT("Режим без датчиков:\t");
		// PRINTL_DATA(sensorOffMode);
		// ENTER;

		// Текущее состояние некоторых устройств
		// PRINT("Реле умной лампы:\t");
		// PRINTL_DATA(comb40.IsRelayOn());
		// PRINT("Датч уммной лампы:\t");
		// PRINTL_DATA(comb40.IsSensorOn());
		// PRINT("Режим уммной лампы:\t");
		// PRINTL_DATA((byte)comb40.ActualMode());
		// ENTER;

		// Общая статистика
		if (debugInfoToSerial) {
			Serial.print(F("За последние "));
			Serial.print(STATISTICS_PERIOD);
			Serial.print(F(" секунд(ы) прошло "));
			Serial.print(cycleCounter);
			Serial.print(F(" циклов. "));
			Serial.print(F("Среднее время цикла: "));
			unsigned int _avgCycleTime = (STATISTICS_PERIOD * 1000000) / cycleCounter;   // Период сработки этого таймера в мкс деленный на количество прошедших за это время циклов
			Serial.print(_avgCycleTime);
			Serial.println(F(" мкс."));
			ENTER;
		}
		cycleCounter = 0;

		// Вывод статистики связи с устройствами
		unsigned int linkPacketCount = 0;
		float linkRatio = 0.0;
		Serial.println(F("Связь:"));
		// Serial.print(F("Пульты:\t\t"));
		// Serial.print(F("01: "));
		// rc1.GetAndResetLinkStatistics(&linkPacketCount, &linkRatio);
		// PrintCommInfo(linkRatio,linkPacketCount);
		// ENTER;
		// Serial.print(F("Включаторы:\t"));
		// Serial.print(F("05: "));
		// relay5.GetAndResetLinkStatistics(&linkPacketCount, &linkRatio);
		// PrintCommInfo(linkRatio,linkPacketCount);
		// PRINT("\t");
		// Serial.print(F("06: "));
		// relay6.GetAndResetLinkStatistics(&linkPacketCount, &linkRatio);
		// PrintCommInfo(linkRatio,linkPacketCount);
		// PRINT("\t");
		// Serial.print(F("07: "));
		// relay7.GetAndResetLinkStatistics(&linkPacketCount, &linkRatio);
		// PrintCommInfo(linkRatio,linkPacketCount);
		// PRINT("\t");
		// Serial.print(F("08: "));
		// relay8.GetAndResetLinkStatistics(&linkPacketCount, &linkRatio);
		// PrintCommInfo(linkRatio,linkPacketCount);
		// PRINT("\t");
		// Serial.print(F("09: "));
		// relay9.GetAndResetLinkStatistics(&linkPacketCount, &linkRatio);
		// PrintCommInfo(linkRatio,linkPacketCount);
		// PRINT("\t");
		// Serial.print(F("10: "));
		// //relay10.GetAndResetLinkStatistics(&linkPacketCount, &linkRatio);
		// PrintCommInfo(linkRatio,linkPacketCount);
		// ENTER;
		Serial.print(F("Аудио:\t\t"));
		// Serial.print(F("15: "));
		// audio15.GetAndResetLinkStatistics(&linkPacketCount, &linkRatio);
		// PrintCommInfo(linkRatio,linkPacketCount);
		// Serial.print(F("16: "));
		// audio16.GetAndResetLinkStatistics(&linkPacketCount, &linkRatio);
		// PrintCommInfo(linkRatio,linkPacketCount);
		// Serial.print(F("17: "));
		// audio17.GetAndResetLinkStatistics(&linkPacketCount, &linkRatio);
		// PrintCommInfo(linkRatio,linkPacketCount);
		Serial.print(F("18: "));
		audio18.GetAndResetLinkStatistics(&linkPacketCount, &linkRatio);
		PrintCommInfo(linkRatio,linkPacketCount);
		PRINT("\t");
		// Serial.print(F("19: "));
		// audio19.GetAndResetLinkStatistics(&linkPacketCount, &linkRatio);
		// PrintCommInfo(linkRatio,linkPacketCount);
		ENTER;
		Serial.print(F("Датчики:\t"));
		// Serial.print(F("25: "));
		// sensor25Ac.GetAndResetLinkStatistics(&linkPacketCount, &linkRatio);
		// PrintCommInfo(linkRatio,linkPacketCount);
		// PRINT("\t");
		// Serial.print(F("26: "));
		// sensor26Ac.GetAndResetLinkStatistics(&linkPacketCount, &linkRatio);
		// PrintCommInfo(linkRatio,linkPacketCount);
		// PRINT("\t");
		// Serial.print(F("27: "));
		// sensor27Dc.GetAndResetLinkStatistics(&linkPacketCount, &linkRatio);
		// PrintCommInfo(linkRatio,linkPacketCount);
		// PRINT("\t");
		// Serial.print(F("28: "));
		// sensor28Dc.GetAndResetLinkStatistics(&linkPacketCount, &linkRatio);
		// PrintCommInfo(linkRatio,linkPacketCount);
		PRINT("\t");
		Serial.print(F("29: "));
		sensor29Dc.GetAndResetLinkStatistics(&linkPacketCount, &linkRatio);
		PrintCommInfo(linkRatio,linkPacketCount);
		ENTER;
		// Serial.print(F("RGB:\t\t"));
		// Serial.print(F("30: "));
		// rgb30.GetAndResetLinkStatistics(&linkPacketCount, &linkRatio);
		// PrintCommInfo(linkRatio,linkPacketCount);
		// ENTER;
		// Serial.print(F("Умные лампы:\t"));
		// Serial.print(F("40: "));
		// comb40.GetAndResetLinkStatistics(&linkPacketCount, &linkRatio);
		// PrintCommInfo(linkRatio,linkPacketCount);
		// PRINT("\t");
		// Serial.print(F("41: "));
		// comb41.GetAndResetLinkStatistics(&linkPacketCount, &linkRatio);
		// PrintCommInfo(linkRatio,linkPacketCount);
		// ENTER;

		// Режим командной строки
		ENTER;
		PrintSerialCmdMode();
	}
	#pragma endregion

	// Общий код для главного цикла для всех модулей, возвращает спец команду от ConfViaSerial полученную из командной строки (длина команды не более SPECIAL_CMD_MAX_LENGTH)
	su::Text _cmd(CommonMainLoop(PIN_LINK_LED, noLink || safetyRebootCondition, NO_LINK_REBOOT_TIMEOUT));

	// Красный диод пульта - не со всеми устройствами есть связь, добавить мигание
	//rc1.LedRed(!linkOk, true);

	// Желтый диод пульта - нестандартный режим работы, добавить мигание
	//rc1.LedYellow(sensorOffMode || manMode, true);

	// Белый диод на мастере - нестандартный режим работы
	// digitalWrite(PIN_YELLOW_LED,sensorOffMode || manMode);

	// Не используется - белый диод на мастере
	digitalWrite(PIN_WHITE_LED,false);
	
	// РУЧНОЕ УПРАВЛЕНИЕ С ПК
	#pragma region MANUAL CONTROL
	if (serialCmdMode == SerialCmdMode::control) {
		su::Text _manCmd[SERIAL_CMD_MAX_COUNT];
		int _amount = _cmd.split(_manCmd,SERIAL_CMD_MAX_COUNT,SERIAL_CMD_DIVIDER);
		if (_amount > 0) {
			// Команда получена
			ENTER;
			if (_manCmd[0] == "SetVolume") {
				byte _byte = (byte)_manCmd[1];
				audio18.SetVolume(_byte);
				PRINT("Установлена громкость: ");
				PRINTL_DATA(_byte);
			}
			if (_manCmd[0] == "PlayAlarm") {
				// Воспроизведение
				audio18.PlayTrackOnce(A_FOLDER_DEFAULT,A_TRACK_ALARM);
				PRINTL("Воспр сигнал тревоги.");
			}
			// if (_manCmd[0] == "rgb") {
			// 	// Тест RGB
			// 	byte _r = _manCmd[1].toInt();
			// 	byte _g = _manCmd[2].toInt();
			// 	byte _b = _manCmd[3].toInt();
			// 	PRINTL_DATA(_r);
			// 	PRINTL_DATA(_g);
			// 	PRINTL_DATA(_b);
			// 	PRINT_DATA(rgb30.IsOn());
			// 	rgb30.Set(_r,_g,_b);
			// }
			// if (_manCmd[0] == "combRelay") {
			// 	comb41.SetState(_manCmd[1].toBool());
			// }
			// if (_manCmd[0] == "combMode") {
			// 	comb41.SetMode((Mode::Mode)_manCmd[1].toInt());
			// }
			ENTER;
		}
	}
	#pragma endregion
	
	// РАБОТА С ПУЛЬТОМ
	/*
	#pragma region RC

	switch (rc1.TrgPressed()) {
	case '#':
		// Нажата остновка воспроизведения
		ENTER;
		PRINTL("СТОП ВОСПР С ПУЛЬТА.");
		ENTER;
		audio18.Stop();
		//audio19.Stop();
		break;
	case '0':
		// Режим без датчиков
		ENTER;
		if (!sensorOffMode) {
			PRINTL("ВКЛЮЧЕН РЕЖИМ РАБОТЫ БЕЗ ДАТЧИКОВ.");
			sensorOffMode = true;
		}
		else {
			PRINTL("ВЫКЛЮЧЕН РЕЖИМ РАБОТЫ БЕЗ ДАТЧИКОВ.");
			sensorOffMode = false;
		}
		ENTER;
		break;
	case '*':
		// Ручной режим
		ENTER;
		if (!manMode) {
			PRINTL("ВКЛЮЧЕН РУЧНОЙ РЕЖИМ.");
			manMode = true;
		}
		else {
			PRINTL("ВЫКЛЮЧЕН РУЧНОЙ РЕЖИМ.");
			manMode = false;
		}
		ENTER;
		break;
	case '1':
		// Мал прожектор
		lSmall = !lSmall;
		ENTER;
		PRINT("МАЛ ПРОЖЕКТОР С ПУЛЬТА: ");
		PRINT_DATA(lSmall);
		ENTER;
		break;
	case '2':
		// Цветной прожектор
		lBig = !lBig;
		ENTER;
		PRINT("ЦВЕТНОЙ ПРОЖЕКТОР С ПУЛЬТА: ");
		PRINT_DATA(lBig);
		ENTER;
		break;
	case '4':
		// Воспр приветствие
		audio18.PlayTrackOnce(A_FOLDER_DEMO,A_TRACK_HELLOW);
		PRINTL("ВОСПР ПРИВЕТСТВИЕ С ПУЛЬТА.");
		ENTER;
		break;
	case '5':
		// Воспр "не ори"
		audio18.PlayTrackOnce(A_FOLDER_DEMO,A_TRACK_NO_SCREAM);
		PRINTL("ВОСПР <НЕ ОРИ!> С ПУЛЬТА.");
		ENTER;
		break;
	default:
		break;
	}
	#pragma endregion
	*/

	// РАБОТА СИСТЕМЫ
	#pragma region SIGNAL HANDLING

	// При переводе в ручной режим
	// static bool manModeTrg;
	// if (manMode && !manModeTrg) {
	// 	// Фронт включения ручного режима
	// 	audio18.Stop();
	// 	lSmall = false;
	// 	lBig = false;
	// }
	// // При переводе в авто
	// if (!manMode && manModeTrg) {
	// 	// Фронт выключения ручного режима
	// 	;
	// }
	// manModeTrg = manMode;

	// Таймеры
	// static TonTimer lInOffTimer;
	// lInOffTimer.Parameters(lSmall && !_sensIn && !manMode,L_DELAY);
	
	// Работа системы
	// if (!manMode) {
	// 	// Автоматический режим работы
	// 	if (_sensIn) {
	// 		lSmall = true;
	// 		audio18.PlayTrackOnce(A_FOLDER_DEMO,A_TRACK_HELLOW);
	// 	}
	// 	if (_sensSound) {
	// 		lBig = true;
	// 		audio18.PlayTrackOnce(A_FOLDER_DEMO,A_TRACK_NO_SCREAM);
	// 	}
	// 	if (lInOffTimer.Q()) {
	// 		lSmall = false;
	// 	}
	// }

	if (sensor29Dc.TrgOn()) {
		PRINTL("СЕНСОР СРАБОТАЛ.");
		audio18.PlayTrackOnce(A_FOLDER_DEFAULT,A_TRACK_ALARM);
	}

	if (!audio18.IsPlaying()) {
		// На всякий случай если аудио перезагрузилось чтобы не начало воспроизводить
		audio18.Stop();
	}

	// Регулярная перезагрузка каждые пол часа для защиты от ебучих зависаний (только если сейчас не идет воспроизведение)
	static TonTimer safetyRebootTimer;
	safetyRebootTimer.Parameters(true,30.0,TimeFormat::Minutes);
	if (safetyRebootTimer.Q() and !audio18.IsPlaying()) {
		safetyRebootCondition = true;
	}

	#pragma endregion
	
	// НАСТРОЙКА СИСТЕМЫ С ПК
	/*
	#pragma region REMOTE CONFIGURATION
		if (serialCmdMode == SerialCmdMode::confSystem) {
			su::Text _confCmd[SERIAL_CMD_MAX_COUNT];
			_cmd.split(_confCmd,SERIAL_CMD_MAX_LENGTH,SERIAL_CMD_DIVIDER);
			void* pModule = nullptr;
			byte _id = _confCmd[0].toInt();
			switch (_id) {	// Настройка указателя pModule на модуль с нужным адресом
			case 1:
				pModule = &rc1;
				break;
			case 5:
				pModule = &relay5;
				break;
			case 6:
				pModule = &relay6;
				break;
			case 7:
				pModule = &relay7;
				break;
			case 8:
				pModule = &relay8;
				break;
			case 9:
				pModule = &relay9;
				break;
			case 18:
				pModule = &audio18;
				break;
			case 19:
				pModule = &audio19;
				break;
			case 25:
				pModule = &sensor25Ac;
				break;
			case 26:
				pModule = &sensor26Ac;
				break;
			case 27:
				pModule = &sensor27Dc;
				break;
			case 28:
				pModule = &sensor28Dc;
				break;
			case 29:
				pModule = &sensor29Dc;
				break;
			}
			if (pModule != nullptr) {
				// Задан корректный номер устройства
				// (*((AudioModule*)pModule)).IsLinkOk(); вот так вызываем методы по указателю на объект
				PGM_P executed = PSTR("Принято к исполнению.");
				if (_confCmd[1] == "set") {									// set ..
					if (_confCmd[2] == "address") {							// set address
						int _int = _confCmd[3].toInt16();
						if (_int>0 && _int<ADDRESS_LENGTH) {
							(*((Module*)pModule)).SetDeviceID((byte)_int);
							FPRINTL(executed);
						}
					}
					else if (_confCmd[2] == "channel") {					// set channel
						int _int = _confCmd[3].toInt16();
						if (_int>=0 && _int<=125) {
							(*((Module*)pModule)).SetDeviceChannel((byte)_int);
							FPRINTL(executed);
						}
					}
					else if (_confCmd[2] == "sensor") {						// set sensor
						if (_confCmd[3] == "type") {						// set sensor type
							if (_confCmd[4] == "NC") {
								(*((Module*)pModule)).SetSensorType(true);
								FPRINTL(executed);
							}
							else if (_confCmd[4] == "NO") {
								(*((Module*)pModule)).SetSensorType(false);
								FPRINTL(executed);
							}
						}
						else if (_confCmd[3] == "responses") {				// set sensor responses
							int _int = _confCmd[4].toInt16();
							if (_int>=1 && _int<=255) {
								(*((Module*)pModule)).SetResponceNumber((byte)_int);
								FPRINTL(executed);
							}
						}
						else if (_confCmd[3] == "delay") {					// set sensor delay
							int _int = _confCmd[4].toInt16();
							if (_int>=1 && _int<=32767) {
								(*((Module*)pModule)).SetDebounceDelay(_int);
								FPRINTL(executed);
							}
						}
					}
					else if (_confCmd[2] == "watchdog") {					// set watchdog

					}
				}
			}
		}
	#pragma endregion
	*/

	// Сохранение текущего состояния в EEPROM
	// EEPROM.update(EEPROM_ADDR_MAN_MODE,manMode);
	// EEPROM.update(EEPROM_ADDR_SENS_OFF,sensorOffMode);
	// EEPROM.update(EEPROM_ADDR_TR_NUMBER,trackNumber);

	// Привязка выходов к модулям
	// relayLSmall.SetState(lSmall);
	// relayLBig.SetState(lBig);

	// ОБРАБОТКА КАЖДЫЙ ЦИКЛ
	// rc1.Processing();
	// sensor25Ac.Processing();
	// sensor26Ac.Processing();
	// sensor27Dc.Processing();
	// sensor28Dc.Processing();
	// sensor29Dc.Processing();
	audio18.Processing();
	// audio19.Processing();
	// comb40.Processing();
	sensor29Dc.Processing();

	// СВЯЗЬ С УСТРОЙСТВАМИ
	#pragma region COMMUNICATION
	static TonTimer communicationTimer;
	static bool communicationTimerReset = false;
	communicationTimer.Parameters(!communicationTimerReset, COMMUNICATION_PERIOD, TimeFormat::Microseconds); //было 10 000
	communicationTimerReset = false;
	if (communicationTimer.Q()) {
	//if (true) {
		communicationTimerReset = true;
		static byte stepper = 1;      // Какое устройство опрашивается в этот раз
		switch (stepper) {
			case 1:
				//rc1.Communication();
				stepper++;
				//break;
			case 2:
				stepper++;
			case 3:
				stepper++;
			case 4:
				stepper++;
			case 5:
				//relay5.Communication();
				stepper++;
				//break;
			case 6:
				//relay6.Communication();
				stepper++;
				//break;
			case 7:
				//relay7.Communication();
				stepper++;
				//break;
			case 8:
				//relay8.Communication();
				stepper++;
				//break;
			case 9:
				//relay9.Communication();
				stepper++;
				//break;
			case 10:
				//relay10.Communication();
				stepper++;
				//break;
			case 11:
				stepper++;
			case 12:
				stepper++;
			case 13:
				stepper++;
			case 14:
				stepper++;
			case 15:
				//audio15.Communication();
				stepper++;
				//break;
			case 16:
				//audio16.Communication();
				stepper++;
				//break;
			case 17:
				//audio17.Communication();
				stepper++;
				//break;
			case 18:
				audio18.Communication();
				stepper++;
				break;
			case 19:
				//audio19.Communication();
				stepper++;
				//break;
			case 20:
				stepper++;
			case 21:
				stepper++;
			case 22:
				stepper++;
			case 23:
				stepper++;
			case 24:
				stepper++;
			case 25:
				//sensor25Ac.Communication();
				stepper++;
				//break;
			case 26:
				//sensor26Ac.Communication();
				stepper++;
				//break;
			case 27:
				//sensor27Dc.Communication();
				stepper++;
				//break;
			case 28:
				//sensor28Dc.Communication();
				stepper++;
				//break;
			case 29:
				sensor29Dc.Communication();
				stepper++;
				break;
			case 30:
				//rgb30.Communication();
				stepper++;
				//break;
			case 31:
				stepper++;
			case 32:
				stepper++;
			case 33:
				stepper++;
			case 34:
				stepper++;
			case 35:
				stepper++;
			case 36:
				stepper++;
			case 37:
				stepper++;
			case 38:
				stepper++;
			case 39:
				stepper++;
			case 40:	
				//comb40.Communication();
				stepper++;
				//break;
			case 41:
				// comb41.Communication();
				stepper++;
				// break;
			case 42:
				stepper++;
			case 43:
				stepper++;
			case 44:
				stepper++;
			case 45:
				stepper++;
			case 46:
				stepper++;
			case 47:
				stepper++;
			case 48:
				stepper++;
			case 49:
				stepper++;
			default:
				stepper = 1;
				break;
		}
		if (stepper >= ADDRESS_LENGTH) {stepper = 1;} 
	}
	#pragma endregion

}
