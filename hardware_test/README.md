# Sylmazg Light — test sprzętu, v1

## Uruchomienie na Ubuntu
Najpierw odłącz docelowe lampki. Pozostaw tylko dwie przeciwstawne diody LED i wspólny rezystor 330 Ω zgodnie z dokumentacją hardware. Zasilaj przez USB laptopa, bez drugiego źródła zasilania.

Port wykryty na laptopie: `/dev/ttyACM0`. Zmień argument skryptu, jeśli ulegnie zmianie.

Jeżeli `groups` nie zawiera `dialout`:
```bash
sudo usermod -aG dialout "$USER"
newgrp dialout
```
Druga komenda otwiera nową powłokę; alternatywnie wyloguj się i zaloguj. Nie stosuj `sudo arduino-cli`.

Z katalogu `~/projects/diy-projects/esp32c3-sylmazg-light`:
```bash
bash scripts/flash-test.sh /dev/ttyACM0
```
Skrypt kompiluje i wgrywa program. Jeżeli wgranie nie działa, przytrzymaj BOOT, naciśnij RESET i puść BOOT; sprawdź port `arduino-cli board list` i ponów. Po wgraniu, jeśli test nie wystartuje sam, naciśnij RESET.

Osobna kompilacja (bez wgrywania):
```bash
bash scripts/build-test.sh
```

Monitor:
```bash
bash scripts/monitor-test.sh /dev/ttyACM0
```
Wpisz `?` i Enter, by zobaczyć menu. `Ctrl+C` zamyka monitor, nie zatrzymuje programu na ESP.

| Komenda | Wynik |
|---|---|
| `0` | obie diody zgaszone |
| `1` | pierwsza polaryzacja; żółty przewód L1 dodatni |
| `2` | odwrócona polaryzacja; zielony przewód L2 dodatni |
| `3` | naprzemienne świecenie, co 0,5 s |
| `4` | szybkie przełączanie ok. 500 Hz — obie diody wydają się świecić |
| `a` | automatyczna sekwencja testów |
| `?` | pomoc i aktualny tryb |

Po włączeniu zasilania program automatycznie wykonuje pętlę: OFF (1 s), A (2 s), B (2 s), wolne przełączanie (4 s), szybkie przełączanie (5 s), OFF (1 s).

Kolor świecącej diody zależy od montażu; istotne jest, żeby każda polaryzacja zapalała inną diodę.

## Połączenia i konfiguracja
GPIO4 → IN1 + IN3; GPIO5 → IN2 + IN4. OUT1 + OUT3 = L1 (żółty), OUT2 + OUT4 = L2 (zielony). Używamy ESP32C3 Dev Module, USB CDC włączone, upload 115200. Nie ma jeszcze Wi-Fi ani OTA. Stan `00` odłącza wyjścia, a przed zmianą kierunku program wstawia krótką przerwę. Test ma być wykonywany na LED z rezystorem, nie na lampkach pobierających 1,3 A z laptopa.

Do instalacji narzędzi, jeśli jeszcze ich nie masz:
```bash
mkdir -p "$HOME/.local/bin"
curl -fsSL https://raw.githubusercontent.com/arduino/arduino-cli/master/install.sh | BINDIR="$HOME/.local/bin" sh
export PATH="$HOME/.local/bin:$PATH"
arduino-cli config add board_manager.additional_urls https://espressif.github.io/arduino-esp32/package_esp32_index.json
arduino-cli core update-index
arduino-cli core install esp32:esp32
```
