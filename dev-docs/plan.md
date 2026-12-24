<!--
SPDX-FileCopyrightText: none
SPDX-License-Identifier: CC0-1.0
-->
# Plan przebudowy

Samodzielny edytor wideo wywodzący się z Kdenlive: **możliwości DaVinci Resolve, prostota CapCuta**.
Rozwijany niezależnie od Kdenlive. Kod pozostaje na licencji GPL-3.0, z zachowaniem informacji o autorach.

## Ustalenia

| Temat | Decyzja |
|---|---|
| Odbiorcy | Półprofesjonaliści i profesjonaliści, ale z prostą obsługą |
| Systemy | Linux i Windows |
| Sposób pracy | Stopniowo, program działa po każdym kroku |
| Priorytet | Najpierw nowy wygląd i obsługa |
| Stare projekty | Import projektów `.kdenlive`, zapis docelowo w nowym formacie |
| Funkcje wyróżniające | Węzły koloru oraz szablony i animacje |
| Budowanie i testy | GitHub Actions |
| Nazwa | Verna Studio |
| Kolor akcentu | Bursztynowy |

## Interfejs

- **Cztery zakładki:** Montaż, Kolor, Dźwięk, Eksport.
- **Podgląd i oś czasu nie zmieniają miejsca** przy przełączaniu zakładek. Zmieniają się tylko narzędzia wokół nich.
- **Właściwości klipu** w stałym panelu po prawej, w dwóch zakładkach:
  - **Klip:** obraz (położenie, skala, obrót, krycie, kadrowanie, odbicie), dźwięk i prędkość. Zmiana dotyczy wszystkich
    zaznaczonych klipów. Obraz i dźwięk mają po jednym rombie klatek kluczowych, docelowo każde ustawienie będzie miało własny.
  - **Efekty:** lista efektów klikniętego klipu.
- **Ramka na podglądzie** do przesuwania, skalowania i obracania pojawia się po kliknięciu obrazu i znika po kliknięciu obok.
- **Panele** są domyślnie zablokowane, a po odblokowaniu można je przestawiać.
- **Oś czasu** jest klasyczna, a tryb magnetyczny włącza się jednym przyciskiem. Szczegóły niżej.
- **Wygląd:** ciemny, neutralne szarości, które nie zakłamują kolorów filmu.
- **Gęstość:** średnia, rzadsze opcje pod „Więcej”.

### Dopasowanie do ekranu

Decyduje szerokość okna, a nie monitora. Progi są wstępne, do sprawdzenia na działającym programie.

| Szerokość okna | Panele boczne |
|---|---|
| do 1500 px (laptop) | Zwinięte do ikon, wysuwane po kliknięciu |
| 1500-2400 px | Oba otwarte |
| powyżej 2400 px | Oba otwarte, z miejscem na dodatkowy panel |

Na drugi monitor można przenieść podgląd lub dowolny odblokowany panel.

### Zawartość zakładek

| Zakładka | Lewa strona | Prawa strona |
|---|---|---|
| Montaż | Media, efekty, przejścia, tytuły, szablony | Właściwości klipu |
| Kolor | Wykres (rodzaj z listy) | Efekty klipu: maski, LUT i reszta |
| Dźwięk | Na początku zwinięta: media, efekty, widmo dźwięku | Mikser, obok niego efekty klipu |
| Eksport | Kafelki z gotowymi ustawieniami | Ustawienia, przycisk eksportu i lista eksportów |

### Oś czasu

Wygląd:

- **Klip wideo:** miniatury na całej długości, mała nazwa w rogu, wyraźna ramka tylko przy zaznaczeniu.
- **Obraz i dźwięk** to nadal dwa połączone klipy na osobnych ścieżkach.
- **Nagłówki ścieżek** są wąskie: same ikony (wycisz, ukryj, zablokuj). Nazwa i reszta po najechaniu lub pod prawym przyciskiem.
  Po przeciągnięciu krawędzi w prawo pokazują nazwę i wszystkie przyciski.
- **Tryb lekki:** klipy bez miniatur i bez fal dźwięku, tylko kolor i nazwa. Na słabszym komputerze włącza się sam, można to zmienić
  w opcjach osi czasu. Wyłączone miniatury nie są też generowane. Słabszy znaczy: mniej niż 4 wątki procesora lub mniej niż 6 GB pamięci.

Zachowanie:

- **Kliknięcie klipu** zaznacza go. Głowica przeskakuje tylko wtedy, gdy stoi poza tym klipem.
- **Tryb klasyczny:** klip upuszczony na zajęte miejsce trafia na sąsiednią lub nową ścieżkę.
- **Tryb magnetyczny:** ścieżka główna (V1) nie ma dziur. Usunięcie lub skrócenie klipu dosuwa resztę, a upuszczenie między dwa klipy
  je rozsuwa. Klipy z innych ścieżek jadą razem z klipem głównym, przy którym leżą.
  Przycisk jest obok przyciągania. Każda oś czasu pamięta swój tryb w projekcie.
- **Skróty klawiszowe:** gotowe zestawy do wyboru w ustawieniach: obecny, jak w CapCut, jak w DaVinci Resolve.
  Zestaw zmienia tylko skróty do cięcia i przycinania, reszta zostaje. Strona ustawień: Oś czasu.

### Zakładka Montaż: lewy panel

- **Cztery ikony:** Media, Tekst, Efekty, Przejścia. Biblioteka i rzadkie panele są pod „Więcej”.
- **Efekty** jako kafelki z gotowym obrazkiem przykładowym. Na początku około 40 najlepszych w kilku grupach, przycisk „Wszystkie”
  i wyszukiwarka dają dostęp do reszty. Kliknięcie dodaje efekt do zaznaczonych klipów, można go też przeciągnąć.
- **Przejścia** jako kafelki z animacją, upuszczane na styk dwóch klipów.
- **Tekst** ma dwie części: „Napisy” z gotowymi stylami i „Z mowy”, czyli napisy robione automatycznie z nagrania.
  Treść i wygląd napisu zmienia się w panelu po prawej, położenie i rozmiar ramką na podglądzie. Dawne okno napisów
  otwiera przycisk „Edytor napisów”.
  Kliknięcie stylu dodaje napis w miejscu odtwarzania, na ścieżce nad filmem. Nowe napisy trafiają w mediach do folderu „Napisy”.
- **Czcionki** stylów są w programie (`data/fonts`, licencja OFL). Eksport działa w osobnym programie, więc na Linuksie
  dostaje je przez plik fontconfig (`src/titler/titlefonts.cpp`). Paczka dla Windows potrzebuje własnego sposobu.
- **Później:** pisanie wprost na podglądzie, przeciąganie stylów napisów na oś czasu, ruchome napisy, szablony całych filmów.

Po tej części: nowe okno startowe i porządek w menu.

### Okno startowe i menu

- **Okno startowe zawsze przy starcie.** Na pierwszym miejscu nowy projekt: kafelki formatu Poziomy, Pionowy i Kwadrat
  z wyborem rozdzielczości, domyślnymi klatkami/s i przycisk tworzącego projekt. Przycisk „Więcej ustawień…” otwiera
  dotychczasowy kreator z klatkami/s, ścieżkami i przeplotem. Ostatnie projekty są obok, jako kafelki z miniaturą
  (renderowaną w tle przez MLT i trzymaną w cache programu), nazwą i datą.
- **Menu pod przyciskiem ☰.** Na górze najważniejsze czynności: Nowy, Otwórz, Zapisz, Eksport. Poniżej krótkie kategorie:
  Plik, Edycja, Widok, Oś czasu, Narzędzia, Ustawienia, Pomoc. W każdej kategorii najczęstsze pozycje, rzadkie
  w podmenu „Więcej”. Kategorie Media, Sekwencja, Monitor i Znaczniki znikają jako osobne poziomy: ich czynności
  trafiają do Pliku („Media”), Widoku („Monitor”) i Osi czasu („Znaczniki”).
- **Stary pasek menu znika.** Zostaje tylko przycisk ☰ w górnym pasku.

### Zakładka Kolor

Wszystko opiera się na efektach, kołach, krzywych i wykresach, które Kdenlive już ma. Nowy jest układ.

- **Układ:** podgląd na środku u góry, pod nim pasek klipów, na dole obok siebie suwaki, trzy koła i krzywe.
- **Podgląd** ma na początku połowę wysokości. Granicę można przeciągnąć, program ją pamięta osobno dla tej zakładki.
  Przycisk pokazuje obraz na całym ekranie.
- **Pasek klipów:** miniatury w kolejności odtwarzania. Kropki na miniaturze znaczą, że klip ma zmienione kolory.
  Przycisk „Oś czasu” zamienia pasek na pełną oś czasu.
- **Suwaki:** ekspozycja, kontrast, temperatura, odcień, nasycenie, jaskrawość.
- **Krzywe:** jeden wykres z przełącznikiem: wszystkie kolory, czerwony, zielony, niebieski.
- **Zaznaczenie idzie za głowicą:** gdy żaden zaznaczony klip nie jest pod głowicą, program zaznacza klip widoczny w podglądzie.
  Kilka klipów zaznaczonych celowo zostaje. Zmiana koloru przenosi wtedy głowicę na pierwszy z nich, żeby było ją widać.
- **Zmiany dotyczą tylko zaznaczonych klipów**, wszystkich naraz. Każdy klip ma jeden zestaw kolorów, kiedyś dojdą węzły.
- **Przed/po:** przycisk pokazuje obraz bez zmienionych kolorów. Zapisany film i projekt zawsze mają kolory.
- **Na razie nie ma:** gotowych stylów, kopiowania kolorów między klipami, klatek kluczowych dla kolorów.

Kolory klipu są zapisane jako zwykłe efekty Kdenlive (`src/timeline2/model/clipadjustments.cpp`), ukryte na liście efektów.

### Zakładka Dźwięk

Ten sam układ co w Kolorze, też na efektach, które Kdenlive, MLT i FFmpeg już mają.

- **Układ:** u góry podgląd, obok niego suwaki z korektorem, po prawej mikser. Na dole tylko oś czasu, na całą szerokość okna.
- **Panele z lewego paska** otwierają się po lewej i chowają mikser, po zamknięciu mikser wraca. Narzędzia i oś czasu nie zmieniają
  wtedy rozmiaru. W innych zakładkach obie strony mogą być otwarte naraz tylko w szerokim oknie.
- **Ścieżki:** obraz to cienkie paski, ścieżki dźwięku same wypełniają resztę. Przewijanie jest dopiero przy wielu ścieżkach.
  Przeciągnięcie krawędzi zmienia wszystkie ścieżki dźwięku naraz, podwójne kliknięcie wraca do wypełniania. W projekcie nic się nie
  zapisuje, inne zakładki mają swoje wysokości.
- **Klip / Ścieżka:** przełącznik nad narzędziami. Klip to zaznaczone klipy, ścieżka to wszystkie klipy na wybranej ścieżce razem.
- **Suwaki:** głośność, usuń szum, wyraźny głos, równa głośność, mniej syczenia, lewo/prawo. Bez technicznych nazw.
  Głośność i lewo/prawo ścieżki to te same wartości co w mikserze.
- **Korektor:** pięć gotowych punktów od niskich do wysokich tonów, w tle widmo odtwarzanego dźwięku. Podwójne kliknięcie zeruje punkt.
- **Przed/po:** przycisk odtwarza dźwięk bez tych narzędzi. Zapisany film i projekt zawsze je mają.
- **Mikser:** jeden pionowy suwak na ścieżkę z miernikiem, wyciszenie i solo. Balans, nagrywanie i efekty są w menu ścieżki.
- **Na razie nie ma:** automatycznego ściszania muzyki pod mową, pomiaru głośności do publikacji i przycisku „Nagraj głos”.

Narzędzia opisuje `data/effects/soundtools.xml`, wartości przelicza `src/timeline2/model/clipadjustments.cpp`. Usuwanie szumu wymaga MLT
z modułem `rnnoise`, bez niego suwak jest nieaktywny. W Codespaces nie słychać dźwięku, brzmienie trzeba sprawdzić na laptopie.

### Zakładka Eksport

- **Układ:** kafelki po lewej, podgląd na środku, ustawienia po prawej z przyciskiem „Eksportuj” na dole.
  Na dole okna pasek klipów zamiast osi czasu.
- **Kafelki** według miejsca publikacji: YouTube, TikTok i Reels, Instagram, najwyższa jakość, mały plik, GIF, sam dźwięk.
  Kafelek ustawia wszystko naraz, a rodzaj pliku i resztę można potem zmienić w ustawieniach.
- **Pasek klipów** ma uchwyty zakresu: eksportowana jest tylko część między nimi.
- **Format obrazu** (jak w projekcie, poziomy, pionowy, kwadrat...) widać od razu w podglądzie. Puste miejsce wypełnia
  rozmyte tło albo czarne pasy, można też przyciąć obraz.
- **Liczba klatek** jest do wyboru, dźwięk zostaje równo z obrazem. Karta graficzna przyspiesza eksport, gdy umie zapisać ten rodzaj pliku.
- **Sprawdzenie przed eksportem:** program mówi o problemach, zanim zacznie. Potem widać postęp i listę eksportów.
- **Zaawansowane** (zwinięte): własne ustawienia, podział według znaczników, metadane. Reszta dawnych opcji znika
  (dwa przebiegi, skrypty, ręczne parametry).
- **Jeden eksport naraz:** kolejne czekają na liście. Przy zamykaniu programu można je zostawić w tle.

Wybory i parametry zapisu: `src/render/exportsettings.cpp`, format obrazu i liczba klatek: `src/render/exportplaylist.cpp`,
kolejka: `src/render/renderqueue.cpp`. Eksport z wiersza poleceń nadal używa dawnych gotowych ustawień Kdenlive.

### Okno ustawień

- **Strony według tego, co się robi:** Ogólne, Wygląd, Nowe projekty, Import i klipy, Oś czasu, Podgląd i dźwięk, Nagrywanie,
  Pliki i wydajność, na końcu Dodatki AI.
- **Wygląd:** grupy opcji to karty. Po lewej nazwa i krótki opis, po prawej przełącznik, lista albo liczba.
- **Zaawansowane:** rzadkie i techniczne opcje są zwinięte na dole pasującej strony. Wyszukiwarka sama je rozwija, gdy tam jest wynik.
- **Zapis** po „OK” albo „Zastosuj”, „Anuluj” odrzuca zmiany.
- Kółko myszy przewija stronę i nie zmienia przypadkiem wartości, dopóki pole nie jest kliknięte.

Karty i wiersze tworzy `src/dialogs/settings/settingspage.cpp`, strony układa `src/dialogs/settings/kdenlivesettingsdialog.cpp`.

## Etapy

1. **Fundament:** kod się kompiluje, testy przechodzą na GitHubie.
2. **Szkielet okna:** zakładki, motyw, stałe miejsce podglądu i osi czasu, chowanie paneli.
3. **Panel właściwości:** jeden panel zależny od zaznaczenia. Zakładka „Klip” jest zrobiona. Proste kolory, jeśli powstaną, trafią do zakładki Kolor.
4. **Oś czasu**, w dwóch częściach, każda sprawdzana osobno: najpierw wygląd (klipy, nagłówki, tryb lekki), potem zachowanie (klikanie,
   upuszczanie, tryb magnetyczny, skróty). Płynność i tworzenie tylko widocznych klipów na końcu.
5. **Kolor:** najpierw układ, suwaki, koła, krzywe i wykresy, potem maski ze śledzeniem i węzły.
6. **Szablony i animacje.**
7. **Dźwięk:** najpierw układ, suwaki, korektor i mikser. Potem ściszanie muzyki pod mową, pomiar głośności do publikacji, nagrywanie głosu
   jednym przyciskiem, dowolna liczba punktów korektora. Na końcu szyny i wtyczki.
8. **Nowy format projektu** z importem `.kdenlive`.

Równolegle, przy okazji każdego etapu: rozbijanie `pCore` i największych plików oraz pomiary wydajności.

Paczka dla Windows powstaje przed końcem etapu 2, żeby nowy interfejs od początku był sprawdzany na obu systemach.
