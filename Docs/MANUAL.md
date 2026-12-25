# MORPHOS - uputstvo

## Za pet minuta

1. Otvori **PRESETS** i izaberi zvuk, ili idi strelicama `<` `>` u zaglavlju.
2. Na stranici **MAIN** drži notu i vuci kursor po velikom polju. Svaki ugao pripada jednom motoru: gore lijevo oscilator, gore desno rezonator, dolje desno granulator, dolje lijevo šum. Paneli motora stoje pored svojih uglova.
3. Točkićem miša mijenjaš **Depth**. Na 0 motori zvuče zajedno, bez transformacije; na 100% transformacija je puna.
4. Podigni **Timbre**, **Texture** ili **Dynamics** da promijeniš karakter, mikrostrukturu ili ponašanje zvuka u vremenu.

Srebrni prsten na polju je položaj koji si zadao. Narandžasta tačka je stvarni položaj, sa uračunatim kretanjem i modulacijom. Procenti i trake u uglovima su izmjerene vrijednosti iz motora.

Desni klik na kontrolu: MIDI Learn, zaboravljanje CC-a, početna vrijednost. Dvoklik vraća knob na početnu vrijednost.

## Motori

- **Oscillator**: Waveform je neprekidan (Sine > Triangle > Saw > Square > Pulse > Wavetable > Procedural). Kod Wavetable talasa Shape bira okvir tabele, kod ostalih savija talas.
- **Resonator**: 32 moda. Material se neprekidno kreće kroz osam materijala. Tuned prati harmonike, Inharmonic daje metalne odnose, Hybrid je između. Excitation 0 = udarac, više = neprekidna pobuda.
- **Granular**: čita zvuk iz drugih motora ili iz sopstvenog generatora (Internal). Ako je izabrani izvor isključen, prelazi na Internal. Random Seed određuje slučajnost: isti broj daje isti rezultat.
- **Noise**: devet vrsta. Impulse Rate i Shape utiču na Impulse; Density na Band, Digital, Stochastic, Friction i Turbulence.

## Morph

- **Source**: odnos motora, uvijek jednake ukupne snage. **Coupling** pušta oscilator i šum da pobuđuju rezonator, pa prelaz nije samo miješanje.
- **Timbre / Texture / Dynamics**: Position je koliko si otišao, ostali knobovi su cilj koji se dostiže na 100%.
- **Character** naginje cijelo polje ka tonskom (0%) ili zrnastom i šumnom (100%). **Complexity** dodaje spore, ograničene i ponovljive varijacije. **Smoothing** je vrijeme prelaza.
- **Motion 1 i 2** pomjeraju polje, dubinu, slojeve ili memorije: Smooth, Fracture, Kinetic, Organic. Speed je u Hz; sa Sync koristi Sync Rate.
- **Memory A-D**: klikni STORE pa slovo da sačuvaš zvuk. Klik na slovo vodi do te memorije. Position se kreće između njih, Blend određuje koliko memorije preuzimaju kontrolu. Alt-klik vraća memoriju na panel.

Kada je Blend na 100%, knobovi motora ne mijenjaju zvuk, jer ga tada određuju memorije. Smanji Blend za ručno podešavanje.

## Modulacija, sekvencer, arpeggiator

- Matrica ima 12 slotova. Natural ostavlja izvor kakav jeste, Unipolar ga svodi na 0..1, Bipolar na -1..1.
- Sekvencer prebacuje note u odnosu na držani taster. **Notes** svira, **Morph** pokreće samo X/Y/Depth, nezavisno od nota. **Free Run** svira i bez tastera. Kada je sekvencer nota uključen, arpeggiator čeka.
- Tempo dolazi iz DAW-a; bez njega važi Tempo na stranici SEQUENCER.

## MIDI

| Kontrola | Funkcija |
|---|---|
| Velocity | jačina i pobuda |
| CC1 | Motion 1 Depth (može se promijeniti kroz MIDI Learn), izvor Mod Wheel u matrici |
| CC11 | Expression |
| CC64 | Sustain |
| CC74 | Timbre Morph |
| Aftertouch | Morph Depth |
| Pitch Bend | visina, opseg Bend |

MPE se uključuje na stranici MODULATION: izaberi zonu, broj kanala i opseg bend-a kao na kontroleru.

## Efekti

Redoslijed: Filter > Saturation > Chorus > Spectral Delay > Shimmer > Reverb. Send na mikseru određuje koliko motora ide kroz niz; ostatak zaobilazi sve osim filtera. Spectral Shift daje različitim frekvencijama različito vrijeme odjeka.

## Kvalitet i CPU

Eco: bez oversamplinga, 16 modova, najviše 128 zrna. Standard: 2x, 32 moda, 256 zrna. High: 4x, 384 zrna. Oversampling se smanjuje na visokim sample rate-ovima jer tada nije potreban.

## Preseti

208 fabričkih u osam kategorija. Tvoji preseti su `.morphos` fajlovi (JSON):
Windows `%APPDATA%\MORPHOS\Presets`, macOS `~/Library/Audio/Presets/MORPHOS`, Linux `~/.config/MORPHOS/Presets`.
Master Volume, kvalitet, MPE, Bend i polifonija se ne mijenjaju pri učitavanju preseta.
