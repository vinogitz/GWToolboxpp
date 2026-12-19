# B1 felderítés: `/age` és `/deaths` nyers kódolt válasz

Állapot: csak a nyers kódolt alak felderítése. Nincs parser, nincs óra/perc/halál kinyerés, nincs parancsküldés, nincs archívumírás.

A rögzített sorozatok forrása a forkban már meglévő összehasonlítás és a mellette álló komment. Élő klienses minta ebben a lépésben nem készült.

## `/age` — ebben a térképben, csak percek

Csatorna: `GW::Chat::Channel::CHANNEL_GLOBAL`.

A kód az első 5 `wchar_t` értéket hasonlítja (`wmemcmp`, hossz 5):

```text
0x8101 0x641F 0x86C3 0xE149 0x53E8
```

Ugyanez a literál: `L"\x8101\x641F\x86C3\xE149\x53E8"`.

A kommentben leírt teljes példa, a számargumentummal együtt:

```text
0x8101 0x641F 0x86C3 0xE149 0x53E8 0x101 0x107
```

A komment jelentése: `You have been in this map for n minutes.` A záró `0x107` a komment példája, nem külön élő csomagból kimért érték.

## `/age` — ebben a térképben, óra és perc

Az első 5 `wchar_t`:

```text
0x8101 0x641E 0xE7AD 0xEF64 0x1676
```

Literál: `L"\x8101\x641E\xE7AD\xEF64\x1676"`.

A kommentben leírt teljes példa:

```text
0x8101 0x641E 0xE7AD 0xEF64 0x1676 0x101 0x107 0x102 0x107
```

A komment jelentése: `You have been in this map for n hours and n minutes.` A két `0x107` a komment példája.

## Hol van a forrás

Mindkét sorozat szó szerint ugyanaz ezen a két helyen:

- `GWToolboxdll/Modules/ChatSettings.cpp`, `GW::UI::UIMessage::kWriteToChatLog`
- `GWToolboxdll/Modules/GameSettings.cpp`, `GameSettings::OnServerMessage` (`GW::Packet::StoC::MessageServer`, `GetMessageCore()`)

## Amihez nincs nyers kódolt sorozat

Ezeknek a wiki szerinti szövege ismert ([Special command](https://wiki.guildwars.com/wiki/Special_command)), a `wchar_t` sorozatuk nincs a repóban, és a `0x641F` / `0x641E` valamint a `"You have died" 0x8101` kódkeresés sem adott kódolt mintát:

- `/age`: `You have played this character for hour[s] minute[s] over the past <day[s] or month[s]>.`
- `/age`, Reforged: `<hour[s] second[s]> played outside of outposts.`
- `/age`, Reforged: `<hour[s] second[s]> played in Reforged Mode.`
- `/age`: `Across all characters, you have played for hour[s] minute[s] over the past <day[s] or month[s]>.`
- `/deaths`: `You have died time[s] and have gained experience since death.`

A `ChatFilter.cpp` `0x7BF4` és `0x7BF5` ágai a `You have been playing for...` fáradtságüzenet szűrői. Ez nem a `/age` és nem a `/deaths` válasz. Teljes kódolt üzenet nincs mellettük, csak ez a két első `wchar_t`.

`Gw.exe` a szokásos telepítési utakon nem volt elérhető, ezért ezekre a sorokra élő nyers minta nem készült.

## Diagnosztikai napló

Az `Age Deaths Raw Chat Diag` modul alapból ki van kapcsolva. Bekapcsolva, ha a felhasználó `/age` vagy `/deaths` parancsot küld, 5 másodpercig a `CHANNEL_GLOBAL` `MessageServer` üzenetek nyers `wchar_t` sorozatát írja UTC időbélyeggel a `QuestProgress/diag/b1-age-deaths-raw-chat.log` fájlba. A modul nem parseol, nem küld parancsot, és nem ír archívumot. A hiányzó sorozatok élő mintája ebből a fájlból olvasható ki.
