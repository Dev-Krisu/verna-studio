# Podręcznik redesignu suite: Verna Studio + darktable + Inkscape

Cel: trzy różne programy profesjonalne mają wyglądać jak jedna rodzina —
ten sam szkielet okna, te same zasady paneli, kolorów, ikon i nazw —
ale każdy ma własny „bohater” ekranu i własny jeden, zapamiętywalny akcent.
Wzór: **prostota CapCuta (użytkownik od razu wie, co kliknąć) +
profesjonalizm DaVinci Resolve (profesjonalista ma pełną kontrolę)**.

Ten dokument jest bazą do wszystkich trzech redesignów. Zmieniać można
detale aplikacji, nie zmieniać zasad wspólnych.

---

## 0. Ocena obecnego znaku Verny (nożyczki + taśma, czerwień na czerni)

Mocne strony:

- **Znaczenie w 3 sekundy.** Nożyczki tnące taśmę filmową = montaż. Nie trzeba
  litery ani play.
- **Dynamika.** Przekątna w górę-prawo niesie energię i „nowość”, w odróżnieniu
  od statycznych prostokątów osi czasu.
- **Pamięć kształtu.** Dwa kółka uchwytów + perforacja taśmy to rytm, który łatwo
  narysować ponownie i rozpoznać z daleka.
- **Czerwień na czerni** jest odważna i kreatywna, dobrze pasuje do mrocznego
  edytora wideo.

Rzeczy do poprawienia przed finalizacją:

1. **Kontrast napisu.** „verna studio” w ciemnej czerwieni na czerni jest prawie
   nieczytelne. Napis musi mieć ten sam jasny odcień czerwieni co znak (albo biel
   na ciemnych tłach, czerń na jasnych).
2. **Wersja monochromatyczna.** Logo musi działać w wersji czysto czarnej i czysto
   białej (jedna sylwetka, bez półtonów) — do faviconu, paska zadań, druku 1-kolor.
3. **Małe rozmiary (16–48 px).** Przy 32 px znikną otwory perforacji i środek
   śruby. Potrzebna uproszczona wersja mała: same kółka + ostrza, max 1–2 otwory,
   grubsze linie.
4. **Unikalność — sprawdź przed produkcją.** Nożyczki + taśma to popularny motyw
   w stockowych logo edytorów. Sama kompozycja (pełna sylwetka, przekątna, kółka
   na tarczy) wygląda na wolną, ale przed publikacją zrób osobne wyszukiwanie
   „scissors film strip logo” i sprawdź znaki towarowe w swojej klasie.
5. **Jasne tło.** Na bieli czerwień zostaje, tło zmienia się z czarnego na białe —
   przetestuj obie wersje.

Werdykt: **kierunek dobry i bardziej „gotowy” niż oś czasu**, pod warunkiem
poprawek 1–3. Logo kończymy dopiero po teście małych rozmiarów.

---

## 1. Zasada nadrzędna każdego programu

Zanim ruszysz layout, zapisz jedno zdanie „po co istnieje ten program”:

- **Verna Studio:** „Montuję wideo od pomysłu do gotowego filmu do publikacji.”
- **darktable:** „Wywołuję zdjęcie od surowego pliku do gotowego obrazu.”
- **Inkscape:** „Rysuję grafikę wektorową od pustej kartki do gotowego pliku.”

Wszystkie decyzje układowe mają służyć temu zdaniu. Ekran główny = jedno centrum
pracy (podgląd / zdjęcie / płótno), narzędzia dookoła, nic nie zasłania bohatera.

## 2. Dwa bieguny: CapCut + DaVinci — jak je pogodzić

- **Od CapCuta bierz:** duże cele klikalne (min. 40 px), kafelki zamiast drzew
  menu, gotowe presety z obrazkami, domyślne ustawienia, które „po prostu
  działają”, język ludzki („Eksportuj”, „Napisy”, „Więcej”), zero okien modalnych
  przerywających pracę.
- **Od DaVinci bierz:** pełne panele profesjonalne po prawej, precyzyjne suwaki
  z wartością liczbową, keyframes/historia na wierzchu, brak ukrywania mocy —
  rzadkie opcje istnieją, tylko schowane głębiej, a nie usunięte.
- **Zasada pomostu:** progresywne odsłanianie. Najpierw preset/kafelek →
  potem suwaki → na końcu „Więcej/Zaawansowane”. Użytkownik zaawansowany zawsze
  dojdzie o jeden klik dalej niż początkujący.

## 3. Wspólny szkielet okna (cała suite)

Każdy program = ten sam układ 5 stref. Zmienia się tylko zawartość.

```
┌──────────────────────────────────────────────────────────────┐
│ PASEK GÓRNY: logo/nazwa projektu | center: tryb | ☰ menu   │
├────┬───────────┬──────────────────────────────┬──────────────┤
│RAI │ PANEL     │                              │ PANEL        │
│L   │ LEWY      │        BOHATER EKRANU        │ PRAWY        │
│mo- │ (wybór    │   podgląd / zdjęcie /        │ (właściwości │
│dy  │  rzeczy)  │   płótno — zawsze centrum    │  zaznaczenia)│
│    │           │                              │              │
├────┴───────────┴──────────────────────────────┴──────────────┤
│ STAN / POMOC KONTUKSTOWA: podpowiedź, undo, zoom, status    │
└──────────────────────────────────────────────────────────────┘
```

Reguły:

1. **Lewy rail trybów** — pionowa kolumna ikon po lewej (jak w układzie Verny):
   główne tryby pracy zawsze widoczne, rzadkie pod „Więcej”. Nigdy nie chowaj
   trybu pracy w menu.
2. **Lewy panel = wybór rzeczy** (media, presety, efekty, warstwy, kolekcja).
3. **Prawy panel = właściwości zaznaczonego** (suwaki, kolory, ustawenia).
   Jeden panel prawy na raz; kliknięcie w element na ekranie przełącza go.
4. **Góra = projekt i tryb, nie menu.** Klasyczne menu chowa się pod jeden
   przycisk ☰ z krótkimi kategoriami: Plik / Edycja / Widok / Narzędzia /
   Ustawienia / Pomoc + w każdej „Więcej” dla rzadkich akcji.
5. **Dół = pasek bohatera pomocniczego**, zależny od aplikacji (oś czasu /
   pasek zdjęć / pasek warstw), nigdy nie zasłania centrum.
6. **Nic modalnego bez powodu.** Nowy projekt, eksport, ustawienia — to ekrany
   w tym samym szkielecie albo osobne okna robocze, nie wyskakujące choineczki.

## 4. Adaptacje per aplikacja

### Verna Studio (wideo)
- Bohater: podgląd wideo (środek), oś czasu na dole.
- Lewe tryby: Media / Tekst (Napisy) / Efekty / Przejścia / Kolor / Audio /
  Eksport; Biblioteka i rzadkie pod „Więcej”.
- Prawy panel: właściwości klipu (transform, kolor, dźwięk, napisy).
- Gotowe: presety eksportu wg miejsca publikacji (YouTube/TikTok/…), style
  napisów z miniaturkami, efekty/przejścia jako kafelki z animowanymi podglądami.

### darktable (zdjęcia)
- Bohater: zdjęcie (środek). Dwa tryby = dwa ekrany tego samego szkieletu:
  **Lighttable** (wybór zdjęć; dół = pasek miniaturek, lewy = kolekcja/tag,
  prawy = metadane i szybkie oceny) i **Darkroom** (obróbka; lewy = historia
  operacji, prawy = moduły).
- Moduły prawego panelu pogrupuj jak presety, nie jako długą listę:
  Światło / Kolor / Szczegóły / Obiektyw / Efekty / Eksport — każdy z nagłówkiem
  zwijanym, w środku suwaki + liczby, na górze grupy 2–3 gotowe „looki”
  z miniaturką zdjęcia.
- Historia (stos operacji) zawsze widoczna po lewej — to odpowiednik osi czasu.
- Podglądy zdjęć generowane w tle, cache jak miniaturki ostatnich projektów.

### Inkscape (grafika wektorowa)
- Bohater: białe płótno/artboard na ciemnym tle roboczym (środek).
- Lewy rail = narzędzia rysowania (Zaznacz / Pióro / Kształty / Tekst / Edycja
  węzłów…), górny pasek kontekstowy zmienia się zależnie od narzędzia —
  to jest jego odpowiednik prawego panelu właściwości.
- Prawy panel = jeden wspólny inspektor: Wypełnienie i obrys / Warstwy i obiekty /
  Wyrównanie / Przekształć — przełączany kliknięciem w obiekt, nie 6 osobnych doków.
- Dół = zoom, pasek statusu narzędzia, snapping.

Wspólne dla trzech: te same nazwy kategorii, ten sam przycisk ☰, ten sam
„Więcej”, ta sama logika „kliknij element → jego panel po prawej”.

## 5. System wizualny (tokeny wspólne)

### Kolor
- Jedno ciemne, neutralne tło robocze dla całej suite (np. `#141414` tło okna,
  `#1E1E1E` panele, `#2A2A2A` karty/podniesienia). Szarości trzymaj neutralne,
  bez odcienia — kolor ma nieść tylko jeden akcent.
- **Jeden akcent na aplikację**, używany oszczędnie (zaznaczenie, głowica,
  aktywny tryb, główny przycisk):
  - Verna Studio: czerwień znaku (nożyczki) — propozycja `#E11D3F`-`#F43F5E` skala.
  - darktable: ciepły bursztyn/pomarańcz ciemniowy — akcent „ciepła ciemnia”.
  - Inkscape: chłodny fiolet/indygo — akcent „atramentu wektorowego”.
- Akcent nigdy nie jest kolorem tekstu body ani tłem dużych powierzchni.
- Kontrast tekstu na tle: min. współczynnik ~4.5:1 dla tekstu drobnego
  (ciemnoczerwony napis na czerni z obecnego logo tego nie spełnia — poprawić).
- Kolor nigdy nie koduje sam (np. zaznaczenie = kolor + obrys/grubsza linia).

### Typografia
- Jeden krój bezszeryfowy dla całej suite (systemowy UI albo Inter/Poppins-like);
  waga regular dla tekstu, bold tylko dla nagłówków i aktywnych elementów.
- Skala: 12 (pomocnicze), 13–14 (treść paneli), 16 (nagłówki paneli),
  20+ (tytuł okna startowego). Małe litery w logotypie = luz, w UI = czytelność.

### Ikony
- Grid 24 px, kreska 2 px, zaokrąglone końce — jeden styl we wszystkich trzech.
- Ikona ma znaczenie bez podpisu; podpis pojawia się w railu obok ikony
  (jak w Vernie), bo sama ikona bywa niejednoznaczna.
- Logo ≠ ikony UI. Logo dopracowujemy osobno (patrz §7), ikony UI trzymamy systemowo.

### Geometria i rytm
- Promień rogów: 8–12 px karty/kafelki, 6 px przyciski — miękko, profesjonalnie,
  nigdy ostro i nigdy przesadnie „pigułkowo”.
- Odstępy tylko z wielokrotności 4/8 px. Cele klikalne min. 36–40 px wysokości.
- Podniesienie = jaśniejsze tło + cienka ramka, nie cienie (tryb ciemny).

## 6. Komponenty wspólne (buduj raz, używaj wszędzie)

1. **Kafelki presetów** — obraz/miniaturka + nazwa, klik = zastosuj, drag = upuść
   na element. (Efekty/przejścia w Vernie, style napisów, looki w darktable,
   style wypełnień w Inkscape.)
2. **Suwak z liczbą** — zawsze para: suwak + pole liczbowe edytowalne, reset
   przy dwukliku. Nigdy sam suwak bez wartości.
3. **Sekcja zwijana** w prawym panelu z nagłówkiem; rozwinięta pokazuje suwaki,
   zwinięta samą nazwę + mini-podsumowanie.
4. **„Więcej / Zaawansowane”** — na końcu każdej kategorii: rzadkie opcje,
   import/eksport niestandardowy, ustawienia plików. Istnieją, nie przeszkadzają.
5. **Pasek postępu w miejscu pracy** (render, eksport, generowanie miniaturek)
   zamiast okna modalnego; da się kontynuować przeglądanie.
6. **Cofnij wszystko (Undo) jako pełna historia** — każdy krok widoczny
   (oś/historia), kliknięcie kroku cofa do niego. Jedna operacja użytkownika
   = jeden krok undo, nawet jeśli składa się z kilku technicznych zmian.
7. **Okno startowe** (Verna ma, dodać w darktable/Inkscape): duże kafelki
   głównych formatów/punktów startu + ostatnie projekty ze zdjęciami
   wygenerowanymi w tle. Zawsze przy starcie.

## 7. Logo i branding — reguły dla każdego znaku

Kryteria (wszystkie muszą przejść, nie „większość”):

1. **Znaczenie w 3 sekundy** bez wyjaśnienia (nożyczki+taśma: tak).
2. **Sylwetka działa sama** — wersja 1-kolor czarna i biała bez zmian kształtu.
3. **Małe rozmiary 16/32/48 px** — osobna, pogrubiona wersja mała; szczegóły
   znikające poniżej 48 px usuwaj z wersji małej, nie z dużej.
4. **Jasne i ciemne tło** — obie wersje gotowe przed publikacją.
5. **Unikalność** — wyszukiwanie grafiki + znaków towarowych w klasie
   „oprogramowanie”; generyczność motywu (nożyczki, play, aparat) wymaga
   wyraźnie własnej kompozycji.
6. **Bez litery na siłę** — znak ma nieść sens sam; nazwa obok w logotypie
   (poziomo na duże powierzchnie, pionowo/stacked na kwadrat, sam znak jako ikona).
7. **Jeden plik-matka SVG** — z niego generujesz PNG 2048 (sklep), 512, 256,
   128, 64, 48, 32, 16 oraz .ico/.icns. Nigdy nie rysuj każdego rozmiaru osobno.

Propozycja rozróżnienia suite: wspólny „język” (pełna sylwetka, zaokrąglenia,
jeden akcent na czarnym/ciemnym), osobne motywy: Verna = nożyczki+taśma,
darktable = migawka/przysłona rysowana tą samą grubą kreską,
Inkscape = stalówka/kropka wektorowa. Motywy abstrakcyjne bez znaczenia odrzucaj
(praktyka z tego projektu: „ładny kształt bez znaczenia” zawsze przegrywał).

## 8. Nazwy i język (PL/EN)

- Nazwy trybów i przycisków: czasowniki lub rzeczowniki zadania
  („Eksportuj”, „Napisy”, „Wywołaj”, „Rysuj”) + krótkie kategorie w ☰.
- Jeden termin na jedno pojęcie w całej suite (film/zdjęcie/obiekt ≠ klip×3).
- Teksty UI zawsze z tłumaczeniem PL; terminy eksportowe i zawodowe zostawiaj
  po angielsku tylko tam, gdzie używa ich cała branża (np. RAW, PNG).
- Pusty stan ekranu = obietnica + jeden duży przycisk („Dodaj pierwszy klip”),
  nigdy pusta szara plansza.

## 9. Proces redesignu (krok po kroku, ten sam dla każdej aplikacji)

1. **Audyt zadania** — jedno zdanie (§1) + lista 10 najczęstszych czynności.
2. **Decyzje ABCD z właścicielem** — pytania z konkretnymi opcjami A/B/C/D
   i przykładowymi obrazkami; abstrakcyjnych określeń unikamy
   („przyjazny” nic nie znaczy, obrazek znaczy wszystko).
3. **Szkielet na papierze** — 5 stref (§3) z nazwami paneli; żadnych kolorów.
4. **Komponenty** — najpierw kafelki, suwaki, sekcje (§6), dopiero potem ekrany.
5. **Prototyp/toy-jeden-ekran** — jeden tryb pracy zrobiony do końca
   (np. sam Edytor napisów), przetestowany przez użytkownika, potem reszta.
6. **Logo równolegle** wg §7 — znaczenie ustalamy pytaniami ABCD, rysujemy
   precyzyjnie (wektor/Pillow), testujemy małe rozmiary, szukamy podobieństw.
7. **Testy użytkownika po każdym etapie** — krótka lista „sprawdź to”,
   poprawki jako kolejne kroki undo w historii projektu programu.
8. **Dopiero na końcu** — okna drugorzędne, ustawienia, rzadkie funkcje
   do „Więcej”, tłumaczenia, pakowanie.

## 10. Pułapki, których unikamy

- Kopiowanie cudzego logo „bo podobne do CapCuta/DaVinci” — kierunek tak,
  kształt własny.
- Ukrywanie profesjonalnych opcji zamiast hierarchii (CapCut prostota ≠ brak mocy).
- Każdy panel osobnym oknem dokowanym → chaos. Jeden panel prawy, przełączany.
- Menu z 40 pozycjami → ☰ + kategorie + „Więcej”.
- Kolory wszędzie → neutralne tła + jeden akcent aplikacji.
- Logo tylko w wersji „ładnej na stronie” bez wersji 16 px i 1-kolor.
- Długie buildy/testy całego programu jako warunek postępu — krótkie sprawdzenia
  komponentów wystarczą do decyzji projektowych.

## 11. Checklist przed oddaniem etapu

- [ ] Bohater ekranu nie jest zasłonięty żadnym panelem w typowych rozmiarach okna.
- [ ] Najczęstsza czynność = max 2 kliknięcia od otwarcia programu.
- [ ] Każdy suwak ma liczbę; każde pole ma etykietę po polsku.
- [ ] Undo cofa jedną operację użytkownika jednym krokiem.
- [ ] Wszystkie rzadkie akcje istnieją (w „Więcej”), żadna niezgubiona z oryginału.
- [ ] Logo w rozmiarach 16–2048, w czerni, bieli i kolorze aplikacji.
- [ ] Kontrasty tekstu ≥ ~4.5:1; stan zaznaczony ≠ sam kolor.
- [ ] Okno startowe pokazuje ostatnie projekty z miniaturkami z cache’u.
