# MORPHOS - arhitektura

## Slojevi

```
MorphosCore (C++20, bez zavisnosti)          JUCE sloj
  Parameters   tabela svih parametara   ->   Plugin/PluginProcessor  parametri, MIDI, stanje, preseti
  DSP/*        motori, morph, efekti         GUI/Theme, Controls, Editor
  Presets      fabrička banka
```

`Parameters.h` je jedini izvor istine: jedan red opisuje ID, ime, opseg, početnu vrijednost, jedinicu i izbor. Iz njega nastaju parametri u DAW-u, kontrole u GUI-ju, sadržaj memorija i format preseta. ID-jevi su stabilni i ne smiju se mijenjati.

## Tok signala

```
MIDI > sekvencer / arpeggiator > 16 glasova
glas: Noise > Oscillator > Resonator (pobuđen prethodnim) > Granular (čita ostale) > težine Morph polja
> mikser (pan, mute, solo, send) > Filter > Saturation > Chorus > Spectral Delay > Shimmer > Reverb
> širina, DC blok, limiter > izlaz
```

Veza među motorima ide samo naprijed, pa petlje nisu moguće. Povratne veze (delay, shimmer, chorus, granular) prolaze kroz soft-clip.

## Vrijeme i događaji

`MorphosEngine::process` dijeli blok na segmente od najviše 32 uzorka i siječe ih tačno na MIDI događaju ili koraku sekvencera. Parametri i modulacija računaju se jednom po segmentu, a pojačanja se interpoliraju po uzorku.

## Zašto prelazi ne klikću

| Prelaz | Rješenje |
|---|---|
| kontinuirani parametri | jednopolno uglađivanje (8 ms, morph po Smoothing) |
| izvori | težine jednake snage, zbir kvadrata = 1 |
| materijal rezonatora | geometrijska interpolacija odnosa modova; modovi su prigušene kompleksne rotacije, stabilne dok se frekvencija mijenja |
| frekvencije i vremena u memorijama | geometrijska interpolacija |
| strukturni izbori (vrsta šuma, izvor zrna, mod saturacije) | kratko utišavanje, zamjena, povratak |
| krađa glasa | 4 ms fade pa novi početak |
| učitavanje preseta | kratak fade mastera |

## Rad u realnom vremenu

Bez alokacija, zaključavanja i fajlova u audio niti; test zamjenjuje `operator new/delete` i broji pozive kroz svih 208 preseta. Sve veličine su fiksne: 16 glasova, 32 moda i 32 zrna po glasu, globalni limit zrna, red od 128 događaja.

## CPU: gdje odlazi vrijeme

Oscilator (unison x oversampling), granulator, rezonator, šum - tim redom. Motor čija je težina nula se preskače osim ako ga drugi motor sluša. Rezonator je pisan u grupama od osam modova koje kompajler vektorizuje; nema instrukcija specifičnih za procesor.

## Proširivanje

- Novi parametar: red u `MORPHOS_PARAMS`, čitanje u DSP-u, kontrola u `Editor.cpp`. Stari projekti i preseti ga dobijaju sa početnom vrijednošću.
- Novi fabrički preset: red u `FactoryBank.inc`, zatim `MorphosPresetTests --calibrate Source/Presets/FactoryGains.inc`.
