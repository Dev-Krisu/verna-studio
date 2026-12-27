<!--
SPDX-FileCopyrightText: none
SPDX-License-Identifier: CC0-1.0
-->
# Plan wydania 1.0

Decyzje ustalone przed pierwszym publicznym wydaniem Verna Studio oraz lista
zadań w kolejności wdrożenia. Szczegóły funkcji i dalszych etapów opisuje
[plan przebudowy](plan.md).

[Procedura przygotowania paczek i podpisu](publishing.md). Wersję kompilacji określa CMake. Numer 1.0 w tym planie oznacza cel wydania.

## Ustalenia

| Temat | Decyzja |
|---|---|
| Tożsamość | Pełny rebrand: ID `org.verna.VernaStudio`, binarka `verna`, domena tłumaczeń `verna`, rozszerzenie `.verna`, katalog `~/.config/verna`. |
| Licencja i atrybucja | GPL-3.0 bez zmian, zachowane `COPYING` i `AUTHORS`, widoczna notka „based on Kdenlive” w README, „O programie” i metadanych; bez logo KDE. |
| Linux | AppImage x86-64 z kontenera Arch Linux, z testem uruchomienia na Ubuntu 24.04. Pozostałe dystrybucje wymagają testów. Flatpak później. |
| Windows | Od razu w 1.0: przenośny ZIP bez certyfikatu, z instrukcją SmartScreen; własny build w CI i obsługa czcionek napisów. |
| Format projektu | Domyślny zapis `.verna` jako to samo XML/MLT (bez zmiany prefiksów `kdenlive:*`), otwieranie `.verna` i `.kdenlive`, zostaje „Zapisz jako `.kdenlive`”. |
| Zakres 1.0 | Obecny rdzeń redesignu. Węzły koloru, szablony i animacje, nowy format projektu i pełne audio – po premierze. |
| Wersja | Od razu 1.0 stabilna, bez bety ani RC. |
| Języki | Zostają wszystkie języki z Kdenlive; angielski dopracowany, pozostałe tłumaczenia uzupełniają chętni kontrybutorzy. |
| Jakość | CI buduje Linuksa i Windows, istniejące testy przechodzą, `qmllint` włączony, smoke test startu; obowiązkowa lista kontrolna testów ręcznych na Linux i Windows. |
| Dostępność | Podstawy: obsługa klawiaturą nowych paneli, kontrast i skalowanie UI; bez pełnego audytu WCAG. |
| Współistnienie z Kdenlive | Osobna konfiguracja i cache, czysty start, bez importu ustawień z Kdenlive. |
| Zgłaszanie błędów | GitHub Issues z szablonami, zero telemetrii, DrKonqi wyłączony; tani crash flow: po awarii okno z podglądem i przyciskiem otwierającym wypełnione zgłoszenie. |
| Aktualizacje | Sprawdzanie w tle maks. raz na 24 h, dyskretne powiadomienie, cicha obsługa błędów, przełącznik w ustawieniach, bez tokenów. |
| Podpisy wydań | SHA-256 + podpis GPG sum kontrolnych; Windows bez certyfikatu Authenticode. |
| Dokumentacja | README, user guide, release notes i zrzuty ekranu; sekcja „Coming soon” po angielsku zamiast „Known limitations”. Landing page osobno. |

## Zadania

### 1. Fundament: branding i tożsamość

- [x] Zmienić nazwę projektu i identyfikator aplikacji na `org.verna.VernaStudio`, binarkę na `verna`.
- [x] Ustawić domenę tłumaczeń `verna` i katalog konfiguracji/cache `~/.config/verna`; bez współdzielenia z Kdenlive.
- [x] Nowy plik `.desktop`, metadane AppStream oraz ikona; usunąć nazwę i logo KDE/Kdenlive z widocznych miejsc.
- [x] Zaktualizować okno „O programie” i splash: nazwa Verna Studio, wersja, nota „based on Kdenlive”, autorzy.
- [x] Zachować `COPYING`, `AUTHORS` i nagłówki licencji; notka o pochodzeniu w README i metadanych.
- [ ] Logo: nowe grafiki logo (ikona, splash, .ico) — odkładane na kolejny etap.

### 2. Format projektu `.verna`

- [x] Przyjmować przy otwieraniu oba rozszerzenia: `.verna` i `.kdenlive`.
- [x] Domyślnie zapisywać `.verna` w tym samym formacie XML/MLT, bez zmiany prefiksów `kdenlive:*`.
- [x] Zostawić opcję „Zapisz jako `.kdenlive`”.
- [x] Przegląd wszystkich twardych sprawdzeń `.kdenlive`: dialogi, ostatnie projekty, autosave, backupy, import/archiwizacja, biblioteka, pliki napisów `.srt`, MIME i dwuklik.
- [ ] Test otwarcia i zapisu w obu rozszerzeniach oraz zgodności w obie strony z Kdenlive (test manualny przed release'em).
- [x] Zaktualizować dokumentację formatu i user guide.

### 3. Jakość, CI i dostępność

- [x] Rozszerzyć CI o budowę i testy na Windows obok Linuksa (job `windows` w `.github/workflows/build.yml`).
- [x] Włączyć `qmllint` w CI (`-DBUILD_RUN_QMLLINT=ON`).
- [x] Dodać smoke test uruchomienia programu (start okna startowego) — obowiązkowy krok CI po budowie.
- [ ] Dopisać testy krytycznych ścieżek nowego UI (start, eksport, oś czasu, zapis projektu).
- [ ] Sprawdzić obsługę klawiatury nowych paneli, kontrast ciemnego motywu i skalowanie UI.
- [x] Przygotować obowiązkową listę kontrolną testów ręcznych na Linux i Windows — zobacz `docs/testing-checklist.md`.

### 4. Windows

- [x] Zbudować paczkę przenośnego ZIP w CI (job `windows` w `.github/workflows/build.yml`, MSYS2 UCRT64).
- [x] Obsłużyć czcionki stylów napisów na Windows (odpowiednik mechanizmu fontconfig z Linuksa — `src/titler/titlefonts.cpp`).
- [x] Opisać uruchomienie i obejście SmartScreen („Więcej informacji” → „Uruchom mimo to”) — zobacz `README.md` i `docs/build.md`.
- [ ] Sprawdzić działanie paczki na Windows 10 i 11 zgodnie z listą kontrolną (test manualny, brak lokalnego runnera Windows).

### 5. Linux

- [x] Zbudować AppImage w CI i sprawdzić uruchomienie poza kontenerem na Ubuntu 24.04.
- [ ] Zweryfikować uruchomienie na Ubuntu 24.04+, Debianie 13+, Fedorze i Archu.
- [ ] Opublikować AppImage na GitHub Releases razem z sumami SHA-256 i podpisem GPG.
- [x] Opisać w README i user guide sposób pobrania, uruchomienia i weryfikacji podpisu.

### 6. Wsparcie, awarie i aktualizacje

- [ ] Wyłączyć DrKonqi, żeby raporty nie trafiały do bugtrackera KDE.
- [ ] Po awarii przy następnym starcie pokazać okno z podglądem informacji i przyciskiem otwierającym wypełnione zgłoszenie na GitHubie (użytkownik sam wysyła).
- [x] Dodać szablony zgłoszeń błędów i propozycji funkcji na GitHubie oraz instrukcję zbierania logów.
- [ ] Dodać sprawdzanie aktualizacji w tle maks. raz na 24 h: dyskretne powiadomienie z linkiem, ciche błędy, brak tokenów, przełącznik w ustawieniach.
- [ ] Udokumentować, że to jedyne połączenie sieciowe w tle i że nie ma telemetrii.

### 7. Dokumentacja i komunikacja

- [ ] Zaktualizować README, user guide i architekturę pod nowe nazwy, format `.verna`, obsługiwane systemy i wymagania.
- [x] Przygotować [projekt informacji o wydaniu](release-notes.md) i zrzuty ekranu.
- [x] Dodać po angielsku sekcję „Coming soon” z funkcjami z planu (węzły koloru, szablony i animacje, nowy format projektu, pełne narzędzia audio) i linkiem do planu.
- [ ] Przetłumaczyć nowe teksty na angielski; pozostałe języki zostawić do uzupełnienia przez kontrybutorów.
- [ ] Landing page (osobno, poza tym repozytorium).

### 8. Wydanie 1.0

- [ ] Przejść i podpisać listę kontrolną testów ręcznych na Linux i Windows.
- [ ] Zbudować i podpisać wydanie: AppImage, ZIP dla Windows, sumy SHA-256, podpis GPG.
- [ ] Oznaczyć wersję 1.0, opublikować GitHub Releases z release notes i zrzutami.
- [ ] Zaktualizować README linkiem do pobrania i statusem wydania.

## Po premierze

- Węzły koloru, maski ze śledzeniem, gotowe style i kopiowanie kolorów.
- Szablony filmów i animacje.
- Prawdziwy nowy format projektu z importem `.verna` (XML) i `.kdenlive`.
- Automatyczne ściszanie muzyki pod mową, pomiar głośności, nagrywanie głosu, rozbudowany korektor.
- Flatpak, pełny audyt dostępności, dalsze tłumaczenia i optymalizacja wydajności osi czasu.
