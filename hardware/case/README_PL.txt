OBUDOWA STEROWNIKA LED — ESP32-C3 Super Mini + DRV8833, v2.0

Wymiary obudowy po złożeniu: 63 × 38 × 18 mm (bez wystających głów śrub).
ESP32: 22,5 × 18 mm. DRV8833: 18,5 × 16 mm (wymiar podany przez użytkownika).
Gniazdo DRV8833: 19,15 × 16,65 mm, czyli 0,325 mm luzu na każdą stronę.
W osi długości obudowy ustaw dłuższy bok płytki (18,5 mm).

ZMIANY v2:
- wszystkie boczne prowadnice obu płytek: 2 mm zamiast 0,9 mm, dłuższe;
- ograniczniki czołowe: 2 × 4 mm zamiast 1 × 2 mm;
- podesty pod płytki: 4 × 8 mm zamiast 3 × 8 mm;
- wypustki pokrywy: 2 mm zamiast 0,85 mm, 1,8 mm głębokości;
- obrys, otwory, rozstaw śrub M3 oraz wysokość zewnętrzna bez zmian.
- podstawa i pokrywa pozostają kompatybilne wymiarowo z v1.
Projekt zakłada płytki bez długich goldpinów, z przewodami lutowanymi bezpośrednio.

PLIKI DO DRUKU:
- base_insert.stl — podstawa pod 4 mosiężne wkładki M3, otwory Ø4,2 mm,
  komora wkładki głęboka 5,3 mm + dalszy otwór na końcówkę śruby.
  Sprawdź zalecaną średnicę otworu dla posiadanych wkładek przed drukiem.
- base_direct.stl — alternatywna podstawa z otworami prowadzącymi Ø2,7 mm
  do ostrożnego gwintowania M3 w plastiku.
- lid.stl — wspólna pokrywa (zewnętrzną stroną na stole).
- LED_Controller_Case.scad — edytowalny projekt parametryczny OpenSCAD.
- preview.png — wizualizacja modelu; rozmieszczenie elementów PCB poglądowe.

Drukujesz JEDNĄ podstawę i JEDNĄ pokrywę. Nie drukuj obu podstaw równocześnie,
chyba że chcesz wypróbować oba sposoby skręcania.
Śruby: 4 × M3x8 mm z łbem do Ø6,2 mm; M3x10 także mieszczą się teoretycznie,
ale zależy to od długości wkładek i dostępnej przestrzeni.
Podstawy mają dno 2,4 mm i ścianki 2 mm. Pokrywa ma grubość 3 mm.
Śruby co 52 × 27 mm (odległości między osiami).

ZALECENIA DO DRUKU (Ender 3 V3 Pro, dysza 0,4 mm):
- PETG, najlepiej 0,2 mm albo 0,15 mm; 3-4 obrysy; 15-25% wypełnienia.
- Podstawa dnem na stole, pokrywa w orientacji zapisanej w STL.
- Powinno udać się bez podpór: nad USB jest krótki mostek ok. 10 mm,
  a wyjście przewodów LED jest otwarte od góry; w razie słabego mostkowania
  można dołożyć lokalne podpory przy USB.
- Nie skaluj modelu w slicerze (zmieni się też rozmiar gwintów).
- Jeśli konieczna zmiana, edytuj parametry w OpenSCAD, użyj F6 i Eksport STL.

MONTAŻ:
1. Osadź ewentualne tulejki M3 zgodnie z ich zaleceniami. Bez elektroniki!
2. ESP32 umieść od strony otworu USB-C (14 mm szerokości). DRV8833 po drugiej
   stronie (wyjście przewodów 6 mm). Oprzyj płytki na wąskich podestach.
3. W razie potrzeby przytwierdź płytki do podestów niewielką ilością nieprzewodzącej taśmy
   montażowej. Nie zaklejaj układów, anteny ani otworów wentylacyjnych.
4. Przewód LED wyprowadź otwartą szczeliną. Dwa otwory w dnie pozwalają
   dodać małą opaskę kablową jako odciążenie przewodu.
5. Zamknij pokrywę, wkręć cztery śruby, nie dokręcaj nadmiernie.
6. Zasilaj wyłącznie napięciem 5 V DC. Obudowa nie jest przeznaczona do 230 V.
   Nie zamykaj ani nie uruchamiaj układu, jeśli przewody zostają przygniecione,
   coś zwiera lub sterownik nadmiernie się nagrzewa.

Weryfikacja: wszystkie trzy STL wyeksportowane z OpenSCAD, sprawdzone pod
kątem zamkniętej, jednospójnej geometrii, dodatniej objętości i wymiarów.
Nie sprawdzono fizycznego dopasowania, drukowania ani temperatury układu.
Wizualizacja PCB jest poglądowa; sprawdź wysokość elementów i przewodów przed zamknięciem.
