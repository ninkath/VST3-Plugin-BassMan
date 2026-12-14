# BASS MAN

Rørforforsterker og kompressor for bassgitar (VST3 for Windows). Den er bygget som en variant av en klassisk "valve front end" med programmer, men tilpasset bass. Laget med JUCE.

Pluginen har **null latens**, så bassisten kan spille inn gjennom den uten forsinkelse.

## Signalvei

INPUT GAIN, så rumble-filter (HPF), rørtrinn, kompressor, GAIN MAKE-UP og til slutt OUTPUT GAIN.

## Kontroller

| Kontroll | Hva den gjør |
|---|---|
| **INPUT GAIN** | -12 til +24 dB. Bestemmer hvor hardt bassen treffer røret og kompressoren. Rundt 0 er røret varmt og nesten rent. Mot +12 og høyere blir det tydelig knas. |
| **PROGRAM** | Åtte ferdige kompressorprogrammer for bass, pluss MANUAL. |
| **GAIN MAKE-UP** | 0 til +20 dB etter kompressoren. |
| **OUTPUT GAIN** | -24 til +15 dB. |
| **COMP** | Kompressoren inn eller ut. Den gule lampen lyser når den er inne. |
| **HPF** | Rumble-filter på 35 Hz. Det tar bort det som er under bassens laveste tone. |
| **METER** | VU-meteret viser OUT (utgangsnivå) eller GR (gain reduction). 0 VU = -18 dBFS. |
| **THRESHOLD, RATIO, KNEE, ATTACK, RELEASE** | Brukes bare i MANUAL. Ellers er de dimmet. Attack er slow 20 ms eller fast 2 ms. Release er slow 600 ms eller fast 100 ms. |
| **POWER** | Av/på-bryteren slår av hele enheten (bypass). Den følger også bypass-knappen i Cubase. |

### Programmene

| Program | Karakter |
|---|---|
| **Clean DI** | Lett utjevning. Dynamikken beholdes nesten helt. |
| **Finger** | Rund og jevn fingerspill-lyd. |
| **Pick** | Raskere attack som tar toppen av plekter-anslaget. |
| **Slap** | Rask og fast. Holder slap og pop i sjakk. |
| **Fretless** | Sakte og myk. Lar tonene blomstre. |
| **Vintage** | Tykk, jevn lyd i gammel stil. |
| **Rock** | Stram og fremoverlent. |
| **Sustain** | Kraftig kompresjon og lange toner. |

Programmene har innebygd make-up. De spiller derfor omtrent like høyt med et vanlig DI-signal, slik at du kan bytte program uten at volumet hopper. INPUT GAIN bestemmer hvor hardt programmet jobber.

Dobbeltklikk på en knott for å sette den tilbake til standard. Vinduet kan gjøres større og mindre.

## Bygging med GitHub (som før)

1. Lag et nytt, tomt repository på GitHub.
2. Last opp alle filene. Mappen `.github/workflows/` må ligge i roten av repoet.
3. Gå til **Actions**, vent på grønt merke og last ned **BASS-MAN-Windows**.

## Bygge selv på Windows

Med Visual Studio Community ("Desktop development with C++") og Git, i **Developer PowerShell for VS**:

```powershell
cmake -B build -A x64
cmake --build build --config Release --target BassMan_VST3 BassMan_Standalone
```

## Installere i Cubase

Kopier mappen **BASS MAN.vst3** til `C:\Program Files\Common Files\VST3\` og start Cubase. Den ligger under produsenten "Homebrew". Den virker på mono- og stereospor, og en mono bass på et stereospor kommer ut likt på begge sider.

## Tekniske detaljer

- **Rørtrinnet** er en asymmetrisk triodekurve, mest 2. harmoniske. Den har ADAA (antiderivative anti-aliasing), slik at den kan være uten oversampling og latens. Bassen under cirka 90 Hz dempes før røret og løftes like mye etter. Da blir bunnen mindre forvrengt enn mellomtonen og holder seg fast.
- **Kompressoren** er stereolinket og har RMS-detektor og myk eller hard knee.
- **VU-meteret** følger IEC 60268-17, med 99 % utslag på 300 ms.

## Filer

- `Source/DSP/BassEngine.*`: lydprosesseringen og programtabellen
- `Source/DSP/Adaa.h`: rørkurven med anti-aliasing
- `Source/GUI/`: knotter, VU-meter, trykknapper og av/på-bryter
- `Source/PluginProcessor.*`, `Source/PluginEditor.*`: parametere, kobling mot Cubase og panelet
- `tests/`: målinger og skjermbilde (`-DBASSMAN_BUILD_TESTS=ON`)

## Lisens og navn

JUCE er gratis under AGPLv3 eller med en egen JUCE-lisens. Til eget bruk er dette uproblematisk. BASS MAN har ingen tilknytning til TL Audio eller Fender. 
