# esp32c3-sylmazg-light — Hardware V2

## Zawartość
- `schematics/Schemat_w_obudowie.{png,svg}` — widok obudowy, oba moduły od strony elementów, poprawione odbicia płytki ESP (oś X) i DRV8833 (oś Y), aktualne kolory.
- `schematics/Schemat_test_LED.{png,svg}` — dwa LED połączone antyrównolegle z jednym rezystorem 330 Ω / 0,25 W.
- `case/` — obudowa V2 (63 × 38 × 18 mm), pliki STL i projekt OpenSCAD, instrukcja i render. DRV8833 16 × 18,5 mm; cztery śruby M3.

## Połączenia

| Kolor | Od | Do |
|---|---|---|
| Czerwony | ESP 5V | DRV VCC |
| Czarny | ESP GND | DRV GND |
| Niebieski | ESP GPIO4 | DRV IN1 oraz IN3 |
| Fioletowy | ESP GPIO5 | DRV IN2 oraz IN4 |
| Żółty | DRV OUT1 oraz OUT3 | L1 |
| Zielony | DRV OUT2 oraz OUT4 | L2 |

EEP (SLEEP) zostaje niepodłączony, jeśli fabryczna zworka włączająca moduł jest zamknięta; ULT (FAULT) niepodłączony. Oba kanały pracują równolegle. Sprawdź nadruki padów na spodzie swoich modułów przed lutowaniem; elementy SMD na rysunku są poglądowe.

## Programowanie i test

Podłącz USB-C ESP32 do laptopa. Podłącz tylko diody testowe, nie cały sznur lampek. Nie podłączaj jednocześnie osobnego zasilacza. Dłuższa nóżka LED = anoda (+), krótsza = katoda (−). Rezystor nie ma polaryzacji. Przed włączeniem upewnij się, że nie ma zwarć.

Przewody wyjściowe L1 i L2 w docelowej konfiguracji trafiają do dwóch przewodów lampek. Nie montujemy obecnie dodatkowego 2R2: działanie lampek na 5 V zostało sprawdzone, ale funkcja rezystora w oryginalnym kontrolerze nie jest w pełni potwierdzona. Zmierzony prąd jednej polaryzacji przy 5 V wyniósł około 1,3 A. Należy potwierdzić prąd drugiej polaryzacji oraz dopuszczalny prąd konkretnego modułu i toru VBUS/5V ESP32 przed długotrwałą pracą. Jeśli ten tor nie jest odpowiedni, rozdziel zasilanie 5 V przed ESP32. Nie zwiększaj napięcia lampek ponad 5 V.

## Obudowa
Drukuj jeden wariant podstawy (`base_insert.stl` — wkładki M3 albo `base_direct.stl` — otwory pod bezpośredni gwint w plastiku) i `lid.stl`. Wymiary zweryfikowano cyfrowo, lecz nie testowano fizycznego dopasowania ani temperatury w obudowie. Nie skaluj w slicerze.
