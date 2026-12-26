<!--
SPDX-FileCopyrightText: none
SPDX-License-Identifier: CC0-1.0
-->

# Obowiązkowa lista kontrolna testów ręcznych — Verna Studio 1.0

Ta lista musi zostać wykonana i podpisana przed opublikowaniem wydania 1.0,
zarówno na Linuxie, jak i na Windowsie. Każdy punkt: ✔ (przechodzi) lub ✘ (nie przechodzi, opisz problem).

## Środowisko testowe

| Element | Linux | Windows |
|---|---|---|
| System i wersja | | |
| Wersja Verna Studio | | |
| Tryb pakietu (źródła / AppImage / portable ZIP) | | |

## 1. Uruchomienie paczki

- [ ] Program startuje i pokazuje okno startowe (splash)
- [ ] Okno startowe pokazuje wersję aplikacji
- [ ] Można utworzyć nowy projekt (horizontal, vertical, square)
- [ ] Można otworzyć istniejący projekt `.verna`
- [ ] Można otworzyć istniejący projekt `.kdenlive` (wsteczna zgodność)
- [ ] Można anulować start i przejść do pustego projektu
- [ ] Program zamyka się poprawnie po wybraniu „Quit”

## 2. Oś czasu

- [ ] Można dodać klip wideo na ścieżkę wideo
- [ ] Można dodać klip audio na ścieżkę audio
- [ ] Klip można przesuwać (drag & drop) na osi czasu
- [ ] Klip można przycinać (razor tool / cut)
- [ ] Klip można usuwać (Delete)
- [ ] Undo/redo działa po operacjach na klipach
- [ ] Playhead porusza się podczas odtwarzania
- [ ] Odtwarzanie klipu w monitorze podglądu działa

## 3. Eksport / render

- [ ] Okno eksportu się otwiera
- [ ] Można wybrać preset eksportu (np. MP4-H264/AAC)
- [ ] Można ustawić plik wyjściowy
- [ ] Render projektu kończy się sukcesem (plik wyjściowy istnieje i ma rozsądny rozmiar)
- [ ] Renderowanie można przerwać/anulować

## 4. Dźwięk

- [ ] Ścieżka audio jest widoczna na osi czasu
- [ ] Poziom dźwięku (mierzony przez scopes/miernik) zmienia się podczas odtwarzania
- [ ] Można wyciszyć ścieżkę audio (mute)
- [ ] Głośność klipu można regulować

## 5. Okno startowe / projekty

- [ ] Ostatnie projekty są wyświetlane na kafelkach
- [ ] Można otworzyć projekt z listy ostatnich
- [ ] Można usunąć projekt z listy ostatnich
- [ ] Można otworzyć plik przez „Open file” na oknie startowym

## 6. Kontrast i skalowanie UI (motyw ciemny)

- [ ] Tekst jest czytelny na ciemnym tle (kontrast minimum 4.5:1 dla tekstu małego)
- [ ] Akcent bursztynowy (#E09A3E) jest widoczny na przyciskach i elementach aktywnych
- [ ] Ikony są czytelne na ciemnym tle
- [ ] Program skaluje się poprawnie przy zmianie DPI / rozdzielczości

## 7. Obsługa klawiatury

- [ ] Można nawigować po menu za pomocą klawiatury (Tab, Enter, Esc)
- [ ] Skróty klawiszowe dla podstawowych akcji działają (np. Cut, Copy, Paste, Undo, Redo)
- [ ] Focus wskazuje aktywny element (widoczna ramka focusu)

## 8. Zapis projektu

- [ ] „Zapisz” zapisuje projekt jako `.verna`
- [ ] „Zapisz jako” pozwala wybrać `.kdenlive`
- [ ] Autosave tworzy kopię zapasową
- [ ] Po ponownym otwarciu projektu wszystkie klipy i ustawienia są na miejscu

## Podpis

Test przeprowadził: ____________________  Data: ___________

Wynik: ✔ Wszystkie punkty przechodzą / ✘ Niezgodności (opisać poniżej)

Uwagi:

---

Po podpisaniu listy na Linux i Windows, wynik dołączony do release notes 1.0.
