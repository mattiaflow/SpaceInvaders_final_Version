# Space Invaders per Arduino

Un piccolo gioco arcade ispirato a **Space Invaders**, realizzato per Arduino e visualizzato su un display OLED SH1106 da 1,3 pollici (128×64 pixel).

Il giocatore muove la navicella con un potenziometro, spara fino a tre missili e può accumulare Mega bombe. I nemici diventano progressivamente più veloci e frequenti: il secondo tipo compare dopo 20 eliminazioni e si muove a onda, mentre il terzo entra da destra dopo 40 eliminazioni.

## Novità della versione 2.0

- interfaccia grafica animata e scenari che evolvono con il punteggio;
- multisparo progressivo, power-up vita e Mega bombe manuali;
- tre tipi di alieni con movimenti e direzioni differenti;
- Mega Boss finale con barra vita e proiettili;
- best score permanente in EEPROM e schermate finali ridisegnate;
- strutture dati compatte per missili, nemici ed esplosioni multiple.

## Funzionalità

- movimento analogico della navicella;
- pulsante di fuoco e pulsante per la Mega bomba;
- difficoltà progressiva;
- tre tipi di nemici con movimenti differenti;
- multisparo progressivo e Mega bombe con effetto a onda;
- punteggio e sistema di vite;
- power-up vita a punteggi prestabiliti, fino a un massimo di 5;
- Mega Boss finale con due fasi e proiettili nemici;
- vittoria dopo aver raggiunto 80 eliminazioni e distrutto il boss;
- schermate di avvio e fine partita.

## Componenti

- una scheda Arduino compatibile;
- un display OLED SH1106 I²C, 128×64 pixel;
- un potenziometro;
- due pulsanti;
- cavetti e breadboard.

## Collegamenti

| Componente | Collegamento Arduino |
| --- | --- |
| Cursore centrale del potenziometro | A1 |
| Estremi del potenziometro | 5V e GND |
| Pulsante Mega bomba | D7 e GND |
| Pulsante fuoco | D8 e GND |
| OLED SDA | pin SDA della scheda |
| OLED SCL | pin SCL della scheda |
| OLED VCC | alimentazione compatibile con il modulo |
| OLED GND | GND |

I pulsanti usano le resistenze interne `INPUT_PULLUP`, quindi non servono resistenze di pull-up esterne. Verifica sempre la tensione supportata dal tuo modulo OLED prima di alimentarlo.

## Dipendenze

- [U8g2](https://github.com/olikraus/u8g2), installata automaticamente da PlatformIO;
- `EEPROM`, inclusa nel core Arduino;
- `Wire`, inclusa nel core Arduino.

## Installazione e caricamento con PlatformIO

1. Installa l'estensione **PlatformIO IDE** in Visual Studio Code.
2. Scarica o clona questo repository e apri la sua cartella in VS Code.
3. Attendi che PlatformIO installi automaticamente la piattaforma AVR e la libreria U8g2.
4. Collega Arduino Nano e usa **PlatformIO: Upload**.
5. Per leggere i messaggi seriali usa **PlatformIO: Serial Monitor**; la velocità è già impostata a 9600 baud.

La configurazione predefinita usa `nano_new`, adatta ai Nano ATmega328P con nuovo bootloader. Per caricare esplicitamente questo ambiente esegui:

```bash
pio run -e nano_new -t upload
```

Per compilare senza caricare sulla scheda:

```bash
pio run
```

## Come si gioca

- Ruota il potenziometro per muovere la navicella a sinistra e a destra.
- Premi il pulsante su D8 per iniziare e per sparare.
- Premi il pulsante su D7 per usare una Mega bomba disponibile.
- Ogni alieno eliminato vale un punto.
- Un alieno che supera il proprio bordo di uscita fa perdere una vita.
- A 80 punti inizia lo scontro con il Mega Boss.
- La partita termina quando le vite arrivano a zero oppure quando il boss viene distrutto.
- Dopo la vittoria il best score viene azzerato per iniziare una nuova campagna.

## Configurazione

I principali parametri di gioco si trovano all'inizio dello sketch:

```cpp
const byte buttonBomb = 7;
const byte buttonFire = 8;
const int asseX = A1;
const byte MAX_POINTS = 80;
const byte INITIAL_LIVES = 5;
```

Puoi modificarli per cambiare i pin, la durata della partita o il numero iniziale di vite.

## Struttura del progetto

```text
SpaceInvaders_final_Version/
├── src/
│   └── SpaceInvaders_final_Version.ino
├── platformio.ini
├── README.md
└── .gitignore
```

## Autore

Mattia Floriani — versione 2.0, dicembre 2026.

## Licenza

