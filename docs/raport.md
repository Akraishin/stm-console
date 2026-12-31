# Raport projektu 1: MCU Command Console

## Opis struktury programu

`main()` inicjalizuje peryferia wygenerowane przez CubeMX, wywołuje `App_Init()`, a następnie w nieskończonej pętli `App_Process()`. `App_Init()` uruchamia odbiór UART, ustawia diodę, odczytuje rekord ustawień z Flash i startuje licznik czasu.

Jedno wykonanie `App_Process()` składa się z trzech kroków:

1. `HandleConsole()`: pobranie jednej linii z bufora UART, jej analiza i wykonanie komendy.
2. `ContinueFlood()`: dołożenie kolejnej porcji danych `uart flood`, jeśli w buforze nadawczym jest miejsce.
3. Uruchomienie zadań cyklicznych, których czas nadszedł.

| Zadanie | Okres | Działanie |
| --- | --- | --- |
| `Led_BlinkTask` | 500 ms (zmienny) | zmiana stanu diody |
| `Led_DoubleFlashTask` | 2200 ms | dwa szybkie mrugnięcia |
| `LogTask` | 1000 ms | log ze wszystkimi parametrami |
| `ButtonTask` | 5 ms | obsługa przycisku |
| `Led_PatternTask` | 10 ms | odtwarzanie sekwencji mrugnięć |
| `Led_RampTask` | 10 ms | rampa jasności PWM |

Czas odmierza TIM7, który co 1 ms zgłasza przerwanie i zwiększa licznik. `Scheduler_IsDue()` porównuje licznik z planowanym czasem zadania. Następny termin jest liczony od poprzedniego terminu, a nie od chwili wykonania, więc okres się nie rozjeżdża.

W programie nie ma `HAL_Delay()` ani oczekiwania na UART. W przerwaniach są tylko krótkie operacje: licznik czasu, liczniki buforów DMA i odczyt pinu przycisku. Komendy są zawsze wykonywane w pętli głównej.

**Wyjątek sprzętowy.** Kasowanie strony Flash trwa około 22 ms. STM32G491 ma jeden bank Flash, z którego jednocześnie wykonuje się program, dlatego procesor jest w tym czasie zatrzymany przez sprzęt. DMA pracuje dalej, a bufor odbiorczy (512 bajtów) mieści wszystko, co może nadejść w tym czasie (około 250 bajtów), więc komendy nie giną.

## Dokumentacja komend UART

Port ST-LINK, 115200 8N1. Ramka komendy:

```
<moduł> <akcja> [argument 1] [argument 2]\r\n
```

Komendy pisze się małymi literami, a słowa oddziela spacjami. Koniec linii to `\r\n`, ale samo `\r` lub `\n` też jest przyjmowane, ponieważ wiele terminali wysyła po naciśnięciu Enter tylko jeden znak. Linia może mieć najwyżej 63 znaki.

| Komenda | Działanie |
| --- | --- |
| `gpio status` | stan przycisku, stan i tryb LED, tryb obsługi przycisku |
| `led on`, `led off`, `led toggle` | tryb manualny diody |
| `led blink` | powrót do mrugania |
| `button mode poll`, `button mode irq` | odczyt przycisku przez polling lub EXTI |
| `pwm on` | tryb PWM, jasność rośnie stopniowo do ustawionej wartości |
| `pwm off` | wyłączenie PWM i powrót do mrugania |
| `pwm set <0-100>` | wypełnienie w procentach |
| `pwm freq <1-10000>` | częstotliwość w Hz |
| `pwm toggle` | włączenie lub wyłączenie cyklicznego ściemniania i rozjaśniania |
| `dma stat` | wskaźniki bufora RX, liczba odebranych bajtów, overruns, odrzucone wiadomości |
| `uart flood <1-100000>` | wysłanie podanej liczby bajtów |
| `flash write <adres> <hex>` | zapis od 1 do 8 bajtów, adres podzielny przez 8 |
| `flash read <adres> <1-128>` | odczyt bajtów |
| `flash erase` | kasowanie strony testowej |

Komendy `pwm set`, `pwm freq` i `pwm toggle` są dostępne tylko przy włączonym PWM. Komendy `flash` działają na stronie testowej 0x0807F000-0x0807F7FF.

Odpowiedzi zaczynają się od znacznika: `[OK]`, `[INFO]`, `[WARN]` lub `[ERROR]`.

### Błędy

Znak `.` oznacza krótkie mrugnięcie (100 ms), a `-` długie (500 ms).

| Błąd | Przykład | Sekwencja LED |
| --- | --- | --- |
| niepoprawny początek komunikatu | `+led on` | `-.-.` |
| nieznana komenda | `lamp on` | `---...` |
| błędna druga część komendy | `led blue` | `.....` |
| niekompletna komenda | `pwm set` | `..........-----` |
| za dużo argumentów | `led on 1` | `--.` |
| nieprawidłowa wartość | `pwm set 200` | `...---` |
| za długa linia | ponad 63 znaki | `----` |
| błąd operacji Flash | zapis pod zajęty adres | `..........` |

## Opis funkcjonalności

### UART i DMA

DMA zapisuje odebrane bajty do bufora kołowego. Przerwania połowy bufora, końca bufora i ciszy na linii tylko zliczają nowe bajty (`UpdateRxHead`), a `Console_ReadLine()` składa z nich linie w pętli głównej. Licznik `overruns` rośnie, gdy sprzęt zgłosi błąd ORE lub gdy DMA nadpisze nieprzeczytane dane. Po błędzie odbioru HAL zatrzymuje DMA, dlatego odbiór jest wznawiany z pętli głównej.

`Console_Printf()` kopiuje wiadomość do kolejki nadawczej i od razu wraca. Kolejny fragment jest wysyłany po zakończeniu poprzedniego. Wiadomość, która się nie mieści, jest odrzucana w całości i zliczana w `tx_dropped`. Makra `LOGI`, `LOGW` i `LOGE` przyjmują format jak `printf`.

`uart flood` wypełnia kolejkę tylko do połowy, dzięki czemu w trakcie testu nadal wysyłane są logi i odpowiedzi.

### Dioda LED

`led.c` wybiera, co pokazuje dioda: mruganie, stan manualny lub PWM. Sekwencja błędu ma zawsze najwyższy priorytet. W trybie PWM pin PA5 jest na czas sekwencji przełączany na GPIO, a potem dioda wraca do poprzedniego trybu. Podczas podwójnego mrugnięcia zwykłe mruganie jest wstrzymane.

Sygnał PWM generuje TIM2 taktowany z częstotliwością 1 MHz. Rampa zmienia wypełnienie o 1% co 10 ms.

### Przycisk

| Gest | Działanie |
| --- | --- |
| 1 naciśnięcie | szybsze mruganie (okres krótszy o 50 ms, minimum 100 ms) |
| 2 naciśnięcia | wolniejsze mruganie (okres dłuższy o 50 ms, maksimum 2000 ms) |
| 3 naciśnięcia | zapis bieżących ustawień jako bazowych |
| przytrzymanie przez 5 s | powrót do ustawień bazowych i do mrugania |

W trybie `poll` pin jest czytany co 5 ms. W trybie `irq` stan pinu zapisuje przerwanie EXTI przy każdym zboczu, a w trybie `poll` to przerwanie jest wyłączone. Dalsza obsługa jest wspólna: stan musi być stabilny przez 20 ms, a sekwencja kończy się po 300 ms bez naciskania. Naciśnięcie dłuższe niż 0,8 s przerywa sekwencję.

### Flash

Dwie ostatnie strony Flash są wyłączone z obszaru programu w skrypcie linkera:

| Adres | Przeznaczenie |
| --- | --- |
| 0x0807F000 | strona testowa dla komend `flash` |
| 0x0807F800 | rekord ustawień |

Rekord ustawień zawiera numer wersji formatu, licznik zapisów, okres mrugania, wypełnienie i częstotliwość PWM, tryb przycisku oraz CRC-32. Po starcie program zgłasza jego stan: `OK`, `EMPTY`, `CRC FAIL` lub `WRONG VERSION`. Jeśli rekord jest nieprawidłowy, używane są wartości domyślne.

Pamięć programuje się słowami po 8 bajtów, a każde słowo można zapisać tylko raz po skasowaniu strony. Dlatego `flash write` pod zajęty adres zgłasza błąd, zamiast po cichu skasować całą stronę.

## Debugowanie i testy

Moduły bez dostępu do sprzętu (parser, przycisk, scheduler, dioda, rekord ustawień) mają testy jednostkowe w `tests/test_logic.c`, uruchamiane na komputerze poleceniem `make test`. Całość została też sprawdzona w symulacji z zastępczym HAL.

### Pomiar czasu wykonania

Pin PA6 (złącze D12) jest w stanie wysokim, gdy wykonywane jest zadanie cykliczne lub komenda, więc szerokość impulsu to czas wykonania. Zadanie można rozpoznać po okresie impulsów, a komendę po ramce na linii PA3 tuż przed impulsem. Kanały warte podłączenia do analizatora: PA6 (pomiar), PA2 i PA3 (UART), PA5 (LED), PA0 (PWM).

### Porównanie metod

| Metoda | Zalety | Wady |
| --- | --- | --- |
| Debugger (SWD) | podgląd zmiennych i rejestrów, praca krokowa | zatrzymuje program, więc zaburza zależności czasowe |
| Logi UART | działają bez zatrzymywania programu, zachowują historię | formatowanie zajmuje czas procesora, przy 115200 bit/s jeden znak trwa około 87 µs |
| Analizator stanów logicznych | dokładny pomiar czasu, prawie bez wpływu na program, wiele kanałów | nie pokazuje zmiennych, wymaga dodatkowego sprzętu |
| Dioda LED | nie wymaga żadnych narzędzi | przekazuje bardzo mało informacji |
| Testy jednostkowe | szybkie i powtarzalne, nie wymagają płytki | nie sprawdzają peryferiów |

## Źródła

Pierwsza wersja obsługi przycisku i przełączania pinu powstała na podstawie:

- [Implementing a single press, long press and a double press function in HAL for STM32](https://stackoverflow.com/questions/66823397/implementing-a-single-press-long-press-and-a-double-press-function-in-hal-for-s) (Stack Overflow)
- [Changing a PWM complementary pins to GPIO functionality](https://community.st.com/t5/stm32-mcus-embedded-software/changing-a-pwm-complementary-pins-to-gpio-functionality-and-then/td-p/705232) (ST Community)
