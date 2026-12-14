/**
 * SPACE INVADERS - Arduino Nano OLED Game
 * @author MATTIA FLORIANI
 * @version 2.0 - 14/12/2026
 * Schermo: 1.3" OLED SH1106 (128x64px)
 * 
 * DESCRIZIONE DEL GIOCO:
 * Gioco sparatutto retrò ispirato a Space Invaders. Il giocatore controlla una navicella
 * triangolare posizionata nella parte bassa dello schermo e deve abbattere i nemici che
 * scendono dall'alto. I controlli sono:
 * - Potenziometro analogico (A1): muove la nave sinistra/destra
 * - Pulsante fuoco (PIN 8): spara missili verticali verso i nemici
 * - Pulsante bomba (PIN 7): lancia la Mega bomba quando disponibile
 * 
 * MECCANICHE DI GIOCO:
 * • Primo alieno (👤): appare continuamente, velocità aumenta ogni 10 punti (max 6px/frame)
 * • Secondo alieno (👥): sblocca a 20 kill, è più lento e si muove a onda
 * • Terzo alieno: sblocca a 40 kill ed entra da destra
 * • Ogni nemico eliminato = +1 punto
 * • Nemici non abbattuti = -1 vita
 * • Power-up vita ai punteggi prestabiliti (massimo 5 vite totali)
 * • Boss finale: appare a 80 kill; la vittoria richiede la sua distruzione
 * • Sconfitta: perdi tutte le 5 vite
 * 
 * DIFFICOLTÀ PROGRESSIVA:
 * • Velocità nemici: aumenta ogni 10 punti
 * • Frequenza spawn: nemici più frequenti man mano che aumenta il punteggio
 * • Velocità proiettili: aumenta ogni 15 punti (max 8px/frame)
 * • Il gioco raggiunge il massimo carico hardware intorno ai 40-45 kill
 * 
 * STATI DEL GIOCO:
 * - IDLE: schermata di presentazione
 * - RUN: gameplay attivo
 * - BOSSFIGHT: scontro finale
 * - GAMEOVER: risultati finali e attesa (5 secondi) prima di tornare a IDLE
 * - VICTORY: vittoria e azzeramento del best score
 * 
 * HARDWARE:
 * • Display: U8G2 (I2C SH1106 128x64)
 * • Joystick: Potenziometro analogico su A1 + pulsanti su PIN 7 e PIN 8
 * • Risoluzione: 128x64 pixel
 */
#include <U8g2lib.h>
#include <Wire.h>
#include <EEPROM.h>
#include <avr/pgmspace.h>

#define DEBUG_SERIAL 0

U8G2_SH1106_128X64_NONAME_F_HW_I2C oled(U8G2_R0, /* reset=*/U8X8_PIN_NONE);

enum state : uint8_t { idle,
                       run,
                       bossfight,
                       gameover,
                       victory };
state idState = idle;


//DICHIARAZIONE SERVIZZI FISICI
const byte buttonBomb = 7;
const byte buttonFire = 8;
const int asseX = A1;


//COSTANTI
const byte SCREEN_WIDTH = 128;
const byte SCREEN_HEIGHT = 64;
const byte BORDER_Y = 11;
const byte SHIP_Y = 62;
const byte SHIP_SIZE = 5;
const byte ALIEN_SIZE = 8;
const byte ALIEN_SPAWN_MIN_Y = 18;  //pavimento
const byte ALIEN_SPAWN_MAX_Y = 45;  //soffito
const byte INITIAL_MISSILE_SPEED = 3;
const unsigned int EXPLOSION_DURATION = 70;
const unsigned long GAMEOVER_DURATION = 6000;
const byte MAX_POINTS = 80;
const byte INITIAL_LIVES = 5;  // Aumentato da 4 a 5
const byte MAX_MISSILI = 3;
const byte MAX_ESPLOSIONI = 3;
const byte MAX_NEMICI = 3;
const byte PUNTI_DOUBLE_SHOT = 15;
const byte PUNTI_TRIPLE_SHOT = 30;
const uint16_t INTERVALLO_SPARO = 180;
const uint16_t DURATA_AVVISO_POWERUP = 800;
const byte MAX_BOMBE = 3;
const byte ULTIMO_PREMIO_BOMBA = 70;
const byte VELOCITA_ONDA_BOMBA = 4;
const byte BOSS_WIDTH = 28;
const byte BOSS_HEIGHT = 12;
const byte BOSS_MAX_LIFE = 12;
const byte MAX_COLPI_BOSS = 3;
const byte VELOCITA_COLPI_BOSS = 3;
const uint16_t INTERVALLO_BOSS_NORMALE = 900;
const uint16_t INTERVALLO_BOSS_RABBIA = 550;
const uint16_t PROTEZIONE_DOPO_COLPO = 700;
const int EEPROM_BEST_ADDRESS = 0;

//DICHIARAZIONE SERVIZZI LOGICI
byte xship = SCREEN_WIDTH / 2;

struct Proiettile {
  byte x;
  byte y;
  bool attivo;
};

Proiettile missili[MAX_MISSILI] = {};
uint16_t ultimoSparo = 0;
byte livelloSparo = 1;

struct EsplosioneStato {
  byte x;
  byte y;
  uint16_t inizio;
  bool attiva;
};

EsplosioneStato esplosioni[MAX_ESPLOSIONI] = {};

struct Nemico {
  byte x;
  byte y;
  int8_t direzioneY;
  bool attivo;
};

struct TipoNemico {
  uint16_t glifo;
  byte puntiSblocco;
  byte velocitaIniziale;
  byte aumentoVelocitaOgni;
  byte velocitaMassima;
  byte spawnBase;
  byte aumentoSpawnOgni;
  int8_t direzioneX;
  bool ondulante;
};

const TipoNemico tipiNemico[MAX_NEMICI] PROGMEM = {
  { 0x00a4, 0, 1, 15, 6, 40, 5, 1, false },
  { 0x00a5, 20, 1, 25, 4, 30, 20, 1, true },
  { 0x00a7, 40, 2, 20, 5, 35, 10, -1, false }
};

Nemico nemici[MAX_NEMICI] = {};

enum TipoPowerUp : uint8_t {
  POWER_VITA,
  POWER_BOMBA,
  POWER_DOUBLE_SHOT,
  POWER_TRIPLE_SHOT,
  POWER_FULL_LIFE,
  POWER_NESSUNO = 255
};

struct ConfigPowerUp {
  byte punti;
  TipoPowerUp tipo;
};

const ConfigPowerUp powerUps[] PROGMEM = {
  { 30, POWER_VITA },
  { 60, POWER_VITA },
  { 75, POWER_VITA },
  { 79, POWER_FULL_LIFE }
};

const byte NUM_POWER_UP = sizeof(powerUps) / sizeof(powerUps[0]);
byte prossimoPowerUp = 0;
TipoPowerUp powerUpVisualizzato = POWER_NESSUNO;
uint16_t inizioAvvisoPowerUp = 0;

struct OndaBomba {
  byte y;
  bool attiva;
  bool bossColpito;
};

OndaBomba ondaBomba = { 0, false, false };
byte bombeDisponibili = 0;
byte prossimoPremioBomba = 10;
bool pulsanteBombaPronto = true;

struct MegaBoss {
  byte x;
  byte y;
  byte vita;
  int8_t direzioneX;
  bool attivo;
  uint16_t ultimoSparo;
};

struct ProiettileNemico {
  byte x;
  byte y;
  bool attivo;
};

MegaBoss boss = {};
ProiettileNemico colpiBoss[MAX_COLPI_BOSS] = {};
uint16_t ultimoDannoBoss = 0;

byte missileSpeed = INITIAL_MISSILE_SPEED;

unsigned long gameOverStart;

byte points = 0;
byte bestScore = 0;
byte UP = INITIAL_LIVES;

//gestione bottone
const unsigned long attesaPressione = 300;
const unsigned long ritardoPressione = 20;

//melodie


//----------SETUP----------
void setup() {
#if DEBUG_SERIAL
  Serial.begin(9600);
#endif
  oled.begin();
  pinMode(asseX, INPUT);
  pinMode(buttonBomb, INPUT_PULLUP);
  pinMode(buttonFire, INPUT_PULLUP);
  randomSeed(analogRead(A3));

  bestScore = EEPROM.read(EEPROM_BEST_ADDRESS);
  if (bestScore > MAX_POINTS) {
    bestScore = 0;
    EEPROM.update(EEPROM_BEST_ADDRESS, bestScore);
  }

  oled.setFont(u8g2_font_likeminecraft_te);
  //https://github.com/olikraus/u8g2/wiki/fntpic/u8g2_font_likeminecraft_te.png
  //https://github.com/olikraus/u8g2/wiki/u8g2reference#drawtriangle
  oled.clearBuffer();
}

//----------LOOP----------
void loop() {
  oled.clearBuffer();
  //gestione stati
  switch (idState) {
    case idle:
      if (gestioneBottone(buttonFire)) idState = run;
      break;
    case run:
      if (UP == 0) {
        aggiornaRecord();
        idState = gameover;
        gameOverStart = millis();
      } else if (points >= MAX_POINTS) {
        aggiornaRecord();
        avviaBoss();
        idState = bossfight;
      }
      break;
    case bossfight:
      if (UP == 0) {
        aggiornaRecord();
        idState = gameover;
        gameOverStart = millis();
      } else if (boss.vita == 0) {
        aggiornaRecord();
        idState = victory;
        gameOverStart = millis();
      }
      break;
    case gameover:
      if (millis() - gameOverStart >= GAMEOVER_DURATION) {
        resetPartita();
        idState = idle;
      }
      break;
    case victory:
      if (millis() - gameOverStart >= GAMEOVER_DURATION) {
        azzeraRecord();
        resetPartita();
        idState = idle;
      }
      break;
  }

  //gestione funzioni
  switch (idState) {
    case idle:  // in fase di presentazione attesa
      Presentazione();
      break;

    case run:  //in fase di gioco
      Potenziomentro();
      Cornice();
      Sparo();
      gestisciPulsanteBomba();
      Astronave();
      Missile();
      Alieno();
      aggiornaOndaBomba();
      Collisione();
      aggiornaPremiBomba();
      aggiornaPowerUp();
      aggiornaSbloccoSparo();
      Esplosione();
      Punteggio();
      disegnaAvvisoPowerUp();
      break;

    case bossfight:
      Potenziomentro();
      Cornice();
      Sparo();
      gestisciPulsanteBomba();
      Astronave();
      Missile();
      aggiornaBoss();
      aggiornaOndaBomba();
      CollisioneBoss();
      aggiornaColpiBoss();
      Esplosione();
      PunteggioBoss();
      break;

    case gameover:  //fase di fine gioco
      GameOver();
      break;

    case victory:
      Vittoria();
      break;
  }
  oled.sendBuffer();

#if DEBUG_SERIAL
  // Debug seriale
  Serial.print(F("Score "));
  Serial.print(points);
  Serial.print(F(", UP "));
  Serial.println(UP);
  Serial.print(F("faseId: "));
  Serial.println(idState + 1);
#endif
  
  delay(50);
}
//--------Funzioni---------

void apriHeader() {
  oled.setDrawColor(1);
  oled.drawBox(0, 0, SCREEN_WIDTH, 10);
  oled.setDrawColor(0);
}

void chiudiHeader() {
  oled.setDrawColor(1);
}

void Presentazione() {
  // Titolo invertito in stile arcade.
  apriHeader();
  oled.setCursor(25, 9);
  oled.print(F("SPACE INVADERS"));
  chiudiHeader();

  // Alterna l'anteprima dei tre alieni con il teaser del boss.
  if ((millis() / 1800) % 2 == 0) {
    disegnaAnteprimaAlieni();
  } else {
    disegnaAnteprimaBoss();
  }

  disegnaPulsanteStart();

  oled.setCursor(4, 61);
  oled.print(F("BEST "));
  oled.print(bestScore);

  oled.drawTriangle(108 - SHIP_SIZE, SHIP_Y,
                    108 + SHIP_SIZE, SHIP_Y,
                    108, SHIP_Y - SHIP_SIZE);
  oled.drawLine(0, 63, SCREEN_WIDTH - 1, 63);
}

void disegnaAnteprimaAlieni() {
  byte fase = (millis() / 100) % 9;
  byte onda = (millis() / 120) % 8;
  if (onda > 4) {
    onda = 8 - onda;
  }

  oled.drawGlyph(18 + fase, 27, 0x00a4);
  oled.drawGlyph(60, 25 + onda, 0x00a5);
  oled.drawGlyph(102 - fase, 27, 0x00a7);

  // Freccia verso destra.
  oled.drawLine(20, 34, 31, 34);
  oled.drawLine(28, 31, 31, 34);
  oled.drawLine(28, 37, 31, 34);

  // Indicatore del movimento ondulante.
  oled.drawLine(57, 34, 60, 31);
  oled.drawLine(60, 31, 63, 37);
  oled.drawLine(63, 37, 66, 34);

  // Freccia verso sinistra.
  oled.drawLine(96, 34, 107, 34);
  oled.drawLine(96, 34, 99, 31);
  oled.drawLine(96, 34, 99, 37);
}

void disegnaAnteprimaBoss() {
  const byte x = 40;
  const byte y = 16;

  oled.drawFrame(x + 7, y, 34, 11);
  oled.drawLine(x, y + 4, x + 7, y + 4);
  oled.drawLine(x + 41, y + 4, x + 48, y + 4);
  oled.drawLine(x + 11, y + 11, x + 7, y + 14);
  oled.drawLine(x + 37, y + 11, x + 41, y + 14);

  if ((millis() / 250) % 2 == 0) {
    oled.drawBox(x + 15, y + 4, 4, 3);
    oled.drawBox(x + 29, y + 4, 4, 3);
  } else {
    oled.drawLine(x + 15, y + 5, x + 18, y + 5);
    oled.drawLine(x + 29, y + 5, x + 32, y + 5);
  }

  oled.setCursor(35, 36);
  oled.print(F("BOSS AT 80"));
}

void disegnaPulsanteStart() {
  bool acceso = (millis() / 400) % 2 == 0;

  if (acceso) {
    oled.drawBox(27, 39, 74, 14);
    oled.setDrawColor(0);
  } else {
    oled.drawFrame(27, 39, 74, 14);
    oled.setDrawColor(1);
  }

  oled.setCursor(35, 49);
  oled.print(F("PRESS FIRE"));
  oled.setDrawColor(1);
}

void GameOver() {
  apriHeader();
  oled.setCursor(37, 9);
  oled.print(F("GAME OVER"));
  chiudiHeader();

  oled.setCursor(9, 23);
  oled.print(F("KILL "));
  oled.print(points);
  oled.setCursor(72, 23);
  oled.print(F("BEST "));
  oled.print(bestScore);
  oled.drawLine(8, 28, 119, 28);

  // Navicella spezzata ed esplosione centrale.
  oled.drawLine(53, 46, 61, 40);
  oled.drawLine(67, 40, 75, 46);
  oled.drawLine(53, 46, 59, 47);
  oled.drawLine(69, 47, 75, 46);
  oled.drawCircle(64, 40, 5);
  oled.drawPixel(48, 36);
  oled.drawPixel(79, 34);
  oled.drawPixel(44, 44);
  oled.drawPixel(83, 46);

  byte secondiRimasti = GAMEOVER_DURATION / 1000;
  unsigned long trascorso = millis() - gameOverStart;
  if (trascorso < GAMEOVER_DURATION) {
    secondiRimasti -= trascorso / 1000;
  }

  bool acceso = (millis() / 400) % 2 == 0;
  if (acceso) {
    oled.drawBox(25, 50, 78, 13);
    oled.setDrawColor(0);
  } else {
    oled.drawFrame(25, 50, 78, 13);
    oled.setDrawColor(1);
  }

  oled.setCursor(35, 60);
  oled.print(F("RESTART "));
  oled.print(secondiRimasti);
  oled.setDrawColor(1);
}

void Vittoria() {
  oled.setCursor(35, 18);
  oled.print(F("YOU WIN"));
  oled.setCursor(17, 34);
  oled.print(F("BOSS DESTROYED"));
  oled.setCursor(35, 50);
  oled.print(F("BEST "));
  oled.print(bestScore);
  oled.drawLine(18, 56, 109, 56);
}


void Potenziomentro() {
  int v = analogRead(asseX);
  xship = map(v, 0, 1024, SCREEN_WIDTH - 5, 5);
}

void Cornice() {
  disegnaSfondoStellare();
  disegnaPavimento();
}

void disegnaSfondoStellare() {
  byte fase = idState == bossfight ? 4 : min((byte)(points / 20), (byte)3);
  byte numeroStelle = 4 + fase * 2;
  byte velocitaSfondo = 140 - fase * 20;
  byte altezzaArea = SHIP_Y - BORDER_Y - 8;
  uint16_t scorrimento = (uint16_t)(millis() / velocitaSfondo);

  for (byte i = 0; i < numeroStelle; i++) {
    byte x = (i * 29 + 11) % SCREEN_WIDTH;
    byte y = BORDER_Y + 3 + ((i * 17 + scorrimento) % altezzaArea);
    byte fineScia = min((byte)(y + fase), (byte)(SHIP_Y - 2));
    oled.drawLine(x, y, x, fineScia);
  }
}

void disegnaPavimento() {
  if (idState == bossfight) {
    oled.drawLine(0, 63, SCREEN_WIDTH - 1, 63);
    if ((millis() / 150) % 2 == 0) {
      oled.drawLine(0, 61, SCREEN_WIDTH - 1, 61);
    } else {
      for (byte x = 0; x < SCREEN_WIDTH; x += 10) {
        oled.drawLine(x, 61, min((byte)(x + 5), (byte)(SCREEN_WIDTH - 1)), 61);
      }
    }
    return;
  }

  if (points < 30) {
    oled.drawLine(0, 63, SCREEN_WIDTH - 1, 63);
  } else if (points < 60) {
    byte spostamento = (millis() / 150) % 8;
    for (byte x = spostamento; x < SCREEN_WIDTH; x += 8) {
      oled.drawLine(x, 63, min((byte)(x + 4), (byte)(SCREEN_WIDTH - 1)), 63);
    }
  } else {
    oled.drawLine(0, 63, SCREEN_WIDTH - 1, 63);
    byte spostamento = (millis() / 120) % 12;
    for (byte x = spostamento; x < SCREEN_WIDTH; x += 12) {
      oled.drawLine(x, 61, min((byte)(x + 5), (byte)(SCREEN_WIDTH - 1)), 61);
    }
  }
}

void Sparo() {
  if (!gestioneBottone(buttonFire)) {
    return;
  }

  uint16_t adesso = (uint16_t)millis();
  if ((uint16_t)(adesso - ultimoSparo) < INTERVALLO_SPARO) {
    return;
  }

  for (byte i = 0; i < livelloSparo; i++) {
    if (!missili[i].attivo) {
      missili[i].attivo = true;
      missili[i].x = xship;
      missili[i].y = SHIP_Y - SHIP_SIZE;
      ultimoSparo = adesso;
      return;
    }
  }
}

void Astronave() {
  // Pulisce lo sfondo dietro la nave per mantenerla leggibile sul pavimento energetico.
  oled.setDrawColor(0);
  oled.drawBox(xship - SHIP_SIZE, SHIP_Y - SHIP_SIZE,
               SHIP_SIZE * 2 + 1, SHIP_SIZE + 1);
  oled.setDrawColor(1);

  // Corpo base della navicella: l'hitbox rimane invariata.
  oled.drawTriangle(xship - SHIP_SIZE, SHIP_Y, xship + SHIP_SIZE, SHIP_Y, xship, SHIP_Y - SHIP_SIZE);

  if (livelloSparo >= 2) {
    // Ali laterali sbloccate insieme al Double Shot.
    oled.drawLine(xship - 5, SHIP_Y - 1, xship - 2, SHIP_Y - 1);
    oled.drawLine(xship + 2, SHIP_Y - 1, xship + 5, SHIP_Y - 1);
  }

  if (livelloSparo >= 3) {
    // Nucleo energetico e motori del Triple Shot.
    oled.drawBox(xship - 1, SHIP_Y - 4, 3, 3);
    oled.drawPixel(xship - 3, SHIP_Y - 2);
    oled.drawPixel(xship + 3, SHIP_Y - 2);
  }
}

void avviaBoss() {
  boss.x = (SCREEN_WIDTH - BOSS_WIDTH) / 2;
  boss.y = 16;
  boss.vita = BOSS_MAX_LIFE;
  boss.direzioneX = 1;
  boss.attivo = true;
  boss.ultimoSparo = (uint16_t)millis();
  ultimoDannoBoss = (uint16_t)millis() - PROTEZIONE_DOPO_COLPO;

  for (byte i = 0; i < MAX_NEMICI; i++) {
    nemici[i].attivo = false;
  }
  for (byte i = 0; i < MAX_MISSILI; i++) {
    missili[i].attivo = false;
  }
  for (byte i = 0; i < MAX_ESPLOSIONI; i++) {
    esplosioni[i].attiva = false;
  }
  for (byte i = 0; i < MAX_COLPI_BOSS; i++) {
    colpiBoss[i].attivo = false;
  }

  ondaBomba.y = 0;
  ondaBomba.attiva = false;
  ondaBomba.bossColpito = false;
}

void disegnaBoss() {
  oled.drawFrame(boss.x + 4, boss.y, 20, 9);
  oled.drawLine(boss.x, boss.y + 3, boss.x + 4, boss.y + 3);
  oled.drawLine(boss.x + 24, boss.y + 3, boss.x + 27, boss.y + 3);
  oled.drawBox(boss.x + 8, boss.y + 3, 3, 3);
  oled.drawBox(boss.x + 17, boss.y + 3, 3, 3);
  oled.drawLine(boss.x + 8, boss.y + 9, boss.x + 5, boss.y + 11);
  oled.drawLine(boss.x + 19, boss.y + 9, boss.x + 22, boss.y + 11);
}

void aggiornaBoss() {
  if (!boss.attivo) {
    return;
  }

  byte velocitaBoss = boss.vita <= BOSS_MAX_LIFE / 2 ? 2 : 1;
  if (boss.direzioneX > 0) {
    if (boss.x + BOSS_WIDTH + velocitaBoss >= SCREEN_WIDTH) {
      boss.direzioneX = -1;
    } else {
      boss.x += velocitaBoss;
    }
  } else {
    if (boss.x <= velocitaBoss) {
      boss.direzioneX = 1;
    } else {
      boss.x -= velocitaBoss;
    }
  }

  disegnaBoss();

  uint16_t adesso = (uint16_t)millis();
  uint16_t intervallo = boss.vita <= BOSS_MAX_LIFE / 2
                          ? INTERVALLO_BOSS_RABBIA
                          : INTERVALLO_BOSS_NORMALE;

  if ((uint16_t)(adesso - boss.ultimoSparo) >= intervallo) {
    for (byte i = 0; i < MAX_COLPI_BOSS; i++) {
      if (!colpiBoss[i].attivo) {
        colpiBoss[i].x = boss.x + BOSS_WIDTH / 2;
        colpiBoss[i].y = boss.y + BOSS_HEIGHT;
        colpiBoss[i].attivo = true;
        boss.ultimoSparo = adesso;
        break;
      }
    }
  }
}

void aggiornaColpiBoss() {
  uint16_t adesso = (uint16_t)millis();

  for (byte i = 0; i < MAX_COLPI_BOSS; i++) {
    if (!colpiBoss[i].attivo) {
      continue;
    }

    oled.drawLine(colpiBoss[i].x, colpiBoss[i].y,
                  colpiBoss[i].x, colpiBoss[i].y + 3);
    colpiBoss[i].y += VELOCITA_COLPI_BOSS;

    bool colpisceNave = colpiBoss[i].y >= SHIP_Y - SHIP_SIZE &&
                        colpiBoss[i].x >= xship - SHIP_SIZE &&
                        colpiBoss[i].x <= xship + SHIP_SIZE;

    if (colpisceNave) {
      colpiBoss[i].attivo = false;
      if ((uint16_t)(adesso - ultimoDannoBoss) >= PROTEZIONE_DOPO_COLPO) {
        if (UP > 0) {
          UP--;
        }
        ultimoDannoBoss = adesso;
        creaEsplosione(xship, SHIP_Y - 4);
      }
    } else if (colpiBoss[i].y >= SCREEN_HEIGHT - 1) {
      colpiBoss[i].attivo = false;
    }
  }
}

void danneggiaBoss(byte danno, byte xImpatto, byte yImpatto) {
  if (!boss.attivo) {
    return;
  }

  creaEsplosione(xImpatto, yImpatto);
  if (danno >= boss.vita) {
    boss.vita = 0;
    boss.attivo = false;

    creaEsplosione(boss.x + 6, boss.y + 5);
    creaEsplosione(boss.x + BOSS_WIDTH - 6, boss.y + 5);
    for (byte i = 0; i < MAX_COLPI_BOSS; i++) {
      colpiBoss[i].attivo = false;
    }
  } else {
    boss.vita -= danno;
  }
}

void CollisioneBoss() {
  if (!boss.attivo) {
    return;
  }

  for (byte i = 0; i < MAX_MISSILI; i++) {
    if (!missili[i].attivo) {
      continue;
    }

    bool hitX = missili[i].x >= boss.x &&
                missili[i].x <= boss.x + BOSS_WIDTH;
    bool hitY = missili[i].y >= boss.y &&
                missili[i].y <= boss.y + BOSS_HEIGHT;

    if (hitX && hitY) {
      byte xImpatto = missili[i].x;
      byte yImpatto = missili[i].y;
      missili[i].attivo = false;
      danneggiaBoss(1, xImpatto, yImpatto);
    }
  }
}

void PunteggioBoss() {
  apriHeader();

  oled.setCursor(1, 9);
  oled.print(F("BOSS"));
  oled.drawFrame(27, 2, 34, 7);
  byte barraVita = (byte)(((uint16_t)boss.vita * 30) / BOSS_MAX_LIFE);
  if (barraVita > 0) {
    oled.drawBox(29, 4, barraVita, 3);
  }

  if (prossimoPremioBomba > 10) {
    oled.setCursor(62, 9);
    oled.print(F("B"));
    oled.print(bombeDisponibili);
  }

  oled.setCursor(80, 9);
  oled.print(F("up "));
  oled.setCursor(96, 9);
  for (byte i = 0; i < UP; i++) {
    oled.print('*');
  }

  chiudiHeader();
}

void Missile() {
  //missile
  missileSpeed = min(INITIAL_MISSILE_SPEED + (points / 15), 8); // Limita velocità massima

  for (byte i = 0; i < MAX_MISSILI; i++) {
    if (missili[i].attivo) {
      byte lunghezzaMissile = SHIP_SIZE + livelloSparo - 1;
      byte testaMissile = missili[i].y - lunghezzaMissile;
      oled.drawLine(missili[i].x, missili[i].y, missili[i].x, testaMissile);

      if (livelloSparo >= 2) {
        oled.drawPixel(missili[i].x - 1, testaMissile + 1);
        oled.drawPixel(missili[i].x + 1, testaMissile + 1);
      }

      if (livelloSparo >= 3) {
        oled.drawLine(missili[i].x - 1, missili[i].y - 4,
                      missili[i].x - 1, missili[i].y - 2);
        oled.drawLine(missili[i].x + 1, missili[i].y - 4,
                      missili[i].x + 1, missili[i].y - 2);
      }

      missili[i].y = missili[i].y - missileSpeed;
      if (missili[i].y <= BORDER_Y + 8) {  //limite con il soffitto
        missili[i].attivo = false;
      }
    }
  }
}

void Alieno() {
  for (byte i = 0; i < MAX_NEMICI; i++) {
    TipoNemico tipo;
    memcpy_P(&tipo, &tipiNemico[i], sizeof(TipoNemico));

    if (points < tipo.puntiSblocco) {
      nemici[i].attivo = false;
      continue;
    }

    byte puntiDalSblocco = points - tipo.puntiSblocco;
    byte velocita = min(
      (byte)(tipo.velocitaIniziale + (puntiDalSblocco / tipo.aumentoVelocitaOgni)),
      tipo.velocitaMassima
    );

    byte riduzioneSpawn = points / tipo.aumentoSpawnOgni;
    byte spawnChance = tipo.spawnBase > riduzioneSpawn
                         ? tipo.spawnBase - riduzioneSpawn
                         : 20;
    if (spawnChance < 20) {
      spawnChance = 20;
    }

    if (!ondaBomba.attiva && (random(100) > spawnChance) && !nemici[i].attivo) {
      nemici[i].attivo = true;
      nemici[i].x = tipo.direzioneX > 0 ? 0 : SCREEN_WIDTH - ALIEN_SIZE;
      nemici[i].y = random(ALIEN_SPAWN_MIN_Y, ALIEN_SPAWN_MAX_Y);
      if (tipo.ondulante) {
        nemici[i].direzioneY = random(2) == 0 ? -1 : 1;
      } else {
        nemici[i].direzioneY = 0;
      }
    }

    if (nemici[i].attivo) {
      oled.drawGlyph(nemici[i].x, nemici[i].y, tipo.glifo);

      if (nemici[i].direzioneY < 0) {
        if (nemici[i].y <= ALIEN_SPAWN_MIN_Y) {
          nemici[i].direzioneY = 1;
        } else {
          nemici[i].y--;
        }
      } else if (nemici[i].direzioneY > 0) {
        if (nemici[i].y >= ALIEN_SPAWN_MAX_Y) {
          nemici[i].direzioneY = -1;
        } else {
          nemici[i].y++;
        }
      }

      if (tipo.direzioneX > 0) {
        nemici[i].x += velocita;
        if (nemici[i].x >= SCREEN_WIDTH - 1) {
          nemici[i].attivo = false;
          if (UP > 0) {
            UP--;
          }
        }
      } else {
        if (nemici[i].x <= velocita) {
          nemici[i].attivo = false;
          if (UP > 0) {
            UP--;
          }
        } else {
          nemici[i].x -= velocita;
        }
      }
    }
  }
}

void creaEsplosione(byte x, byte y) {
  for (byte i = 0; i < MAX_ESPLOSIONI; i++) {
    if (!esplosioni[i].attiva) {
      esplosioni[i].x = x;
      esplosioni[i].y = y;
      esplosioni[i].inizio = (uint16_t)millis();
      esplosioni[i].attiva = true;
      return;
    }
  }
}

bool ciSonoNemiciAttivi() {
  for (byte i = 0; i < MAX_NEMICI; i++) {
    if (nemici[i].attivo) {
      return true;
    }
  }
  return false;
}

void attivaMegaBomba() {
  bool bossDisponibile = idState == bossfight && boss.attivo;
  if (bombeDisponibili == 0 || ondaBomba.attiva ||
      (!ciSonoNemiciAttivi() && !bossDisponibile)) {
    return;
  }

  bombeDisponibili--;
  ondaBomba.y = SHIP_Y;
  ondaBomba.attiva = true;
  ondaBomba.bossColpito = false;
}

void gestisciPulsanteBomba() {
  if (digitalRead(buttonBomb) == HIGH) {
    pulsanteBombaPronto = true;
    return;
  }

  if (!pulsanteBombaPronto) {
    return;
  }

  if (gestioneBottone(buttonBomb)) {
    pulsanteBombaPronto = false;
    attivaMegaBomba();
  }
}

void aggiornaOndaBomba() {
  if (!ondaBomba.attiva) {
    return;
  }

  oled.drawLine(0, ondaBomba.y, SCREEN_WIDTH - 1, ondaBomba.y);
  if (ondaBomba.y < SCREEN_HEIGHT - 1) {
    oled.drawLine(0, ondaBomba.y + 1, SCREEN_WIDTH - 1, ondaBomba.y + 1);
  }

  for (byte i = 0; i < MAX_NEMICI; i++) {
    if (nemici[i].attivo && ondaBomba.y <= nemici[i].y) {
      creaEsplosione(nemici[i].x + 4, nemici[i].y - 4);
      nemici[i].attivo = false;
    }
  }

  if (idState == bossfight && boss.attivo && !ondaBomba.bossColpito &&
      ondaBomba.y <= boss.y + BOSS_HEIGHT) {
    ondaBomba.bossColpito = true;
    danneggiaBoss(2, boss.x + BOSS_WIDTH / 2, boss.y + BOSS_HEIGHT / 2);
  }

  if (ondaBomba.y <= BORDER_Y + VELOCITA_ONDA_BOMBA) {
    ondaBomba.attiva = false;
  } else {
    ondaBomba.y -= VELOCITA_ONDA_BOMBA;
  }
}

void aggiornaPremiBomba() {
  while (prossimoPremioBomba <= ULTIMO_PREMIO_BOMBA &&
         points >= prossimoPremioBomba) {
    if (bombeDisponibili < MAX_BOMBE) {
      bombeDisponibili++;
      powerUpVisualizzato = POWER_BOMBA;
      inizioAvvisoPowerUp = (uint16_t)millis();
    }
    prossimoPremioBomba += 10;
  }
}

void Collisione() {
  for (byte i = 0; i < MAX_MISSILI; i++) {
    if (!missili[i].attivo) {
      continue;
    }

    for (byte j = 0; j < MAX_NEMICI; j++) {
      if (!nemici[j].attivo) {
        continue;
      }

      bool hitX = (missili[i].x >= nemici[j].x) &&
                  (missili[i].x <= nemici[j].x + ALIEN_SIZE);
      bool hitY = (missili[i].y >= nemici[j].y) &&
                  (missili[i].y <= nemici[j].y + ALIEN_SIZE);

      if (hitX && hitY) {
        missili[i].attivo = false;
        nemici[j].attivo = false;
        if (points < MAX_POINTS) {
          points++;
        }
        creaEsplosione(nemici[j].x + 4, nemici[j].y - 4);
        break;
      }
    }
  }
}

void aggiornaPowerUp() {
  while (prossimoPowerUp < NUM_POWER_UP) {
    ConfigPowerUp powerUp;
    memcpy_P(&powerUp, &powerUps[prossimoPowerUp], sizeof(ConfigPowerUp));

    if (points < powerUp.punti) {
      break;
    }

    switch (powerUp.tipo) {
      case POWER_VITA:
        if (UP < INITIAL_LIVES) {
          UP++;
        }
        break;

      case POWER_BOMBA:
        // Gestito separatamente dai premi ogni 10 punti.
        break;

      case POWER_DOUBLE_SHOT:
      case POWER_TRIPLE_SHOT:
        // Gestiti dallo sblocco progressivo dei missili.
        break;

      case POWER_FULL_LIFE:
        UP = INITIAL_LIVES;
        break;

      case POWER_NESSUNO:
        break;
    }

    powerUpVisualizzato = powerUp.tipo;
    inizioAvvisoPowerUp = (uint16_t)millis();
    prossimoPowerUp++;
  }
}

void aggiornaSbloccoSparo() {
  byte nuovoLivello = 1;
  if (points >= PUNTI_TRIPLE_SHOT) {
    nuovoLivello = 3;
  } else if (points >= PUNTI_DOUBLE_SHOT) {
    nuovoLivello = 2;
  }

  if (nuovoLivello <= livelloSparo) {
    return;
  }

  livelloSparo = nuovoLivello;
  powerUpVisualizzato = livelloSparo == 2
                          ? POWER_DOUBLE_SHOT
                          : POWER_TRIPLE_SHOT;
  inizioAvvisoPowerUp = (uint16_t)millis();
}

void disegnaAvvisoPowerUp() {
  if (powerUpVisualizzato == POWER_NESSUNO) {
    return;
  }

  uint16_t adesso = (uint16_t)millis();
  if ((uint16_t)(adesso - inizioAvvisoPowerUp) >= DURATA_AVVISO_POWERUP) {
    powerUpVisualizzato = POWER_NESSUNO;
    return;
  }

  switch (powerUpVisualizzato) {
    case POWER_VITA:
      oled.setCursor(44, 35);
      oled.print(F("+1 LIFE"));
      break;

    case POWER_BOMBA:
      oled.setCursor(44, 35);
      oled.print(F("+BOMB"));
      break;

    case POWER_DOUBLE_SHOT:
      oled.setCursor(31, 35);
      oled.print(F("DOUBLE SHOT"));
      break;

    case POWER_TRIPLE_SHOT:
      oled.setCursor(31, 35);
      oled.print(F("TRIPLE SHOT"));
      break;

    case POWER_FULL_LIFE:
      oled.setCursor(38, 35);
      oled.print(F("FULL LIFE"));
      break;

    case POWER_NESSUNO:
      break;
  }
}

void Esplosione() {
  uint16_t adesso = (uint16_t)millis();

  for (byte i = 0; i < MAX_ESPLOSIONI; i++) {
    if (esplosioni[i].attiva) {
      oled.drawCircle(esplosioni[i].x, esplosioni[i].y, 5);
      oled.drawCircle(esplosioni[i].x, esplosioni[i].y, 9);

      if ((uint16_t)(adesso - esplosioni[i].inizio) >= EXPLOSION_DURATION) {
        esplosioni[i].attiva = false;
      }
    }
  }
}

void Punteggio() {
  apriHeader();

  //punteggio
  oled.setCursor(4, 9);  //X,Y
  oled.print(F("Kill "));
  oled.println(points);

  // Il contatore appare tra punteggio e vite dopo la prima bomba.
  if (prossimoPremioBomba > 10) {
    oled.setCursor(48, 9);
    oled.print(F("B"));
    oled.print(bombeDisponibili);
  }

  //vite e livelli
  oled.setCursor(70, 9);  //X,Y
  oled.print(F("up "));
  oled.setCursor(90, 9);
  switch (UP) {
    case 5: oled.print(F("*****")); break;
    case 4: oled.print(F("****")); break;
    case 3: oled.print(F("***")); break;
    case 2: oled.print(F("**")); break;
    case 1: oled.print(F("*")); break;
    case 0: break;
  }

  chiudiHeader();

}

void resetPartita() {
  points = 0;
  UP = INITIAL_LIVES;
  prossimoPowerUp = 0;
  powerUpVisualizzato = POWER_NESSUNO;
  inizioAvvisoPowerUp = 0;
  bombeDisponibili = 0;
  prossimoPremioBomba = 10;
  pulsanteBombaPronto = true;
  ondaBomba.y = 0;
  ondaBomba.attiva = false;
  ondaBomba.bossColpito = false;

  for (byte i = 0; i < MAX_MISSILI; i++) {
    missili[i].x = 0;
    missili[i].y = 0;
    missili[i].attivo = false;
  }
  ultimoSparo = 0;
  livelloSparo = 1;

  for (byte i = 0; i < MAX_NEMICI; i++) {
    nemici[i].x = 0;
    nemici[i].y = 0;
    nemici[i].direzioneY = 0;
    nemici[i].attivo = false;
  }

  for (byte i = 0; i < MAX_ESPLOSIONI; i++) {
    esplosioni[i].x = 0;
    esplosioni[i].y = 0;
    esplosioni[i].inizio = 0;
    esplosioni[i].attiva = false;
  }

  boss.x = 0;
  boss.y = 0;
  boss.vita = 0;
  boss.direzioneX = 0;
  boss.attivo = false;
  boss.ultimoSparo = 0;
  ultimoDannoBoss = 0;

  for (byte i = 0; i < MAX_COLPI_BOSS; i++) {
    colpiBoss[i].x = 0;
    colpiBoss[i].y = 0;
    colpiBoss[i].attivo = false;
  }

  xship = SCREEN_WIDTH / 2;

  missileSpeed = INITIAL_MISSILE_SPEED;
  gameOverStart = 0;
}

void aggiornaRecord() {
  if (points > bestScore) {
    bestScore = points;
    EEPROM.update(EEPROM_BEST_ADDRESS, bestScore);
  }
}

void azzeraRecord() {
  bestScore = 0;
  EEPROM.update(EEPROM_BEST_ADDRESS, 0);
}


//gestione bottone
bool gestioneBottone(int pulsante) {
  unsigned long inizioPressione = millis();
  // Se il pulsante non è premuto, esci subito
  if (digitalRead(pulsante) != LOW) {
    return false;
  }
  // Se è premuto, controlla la durata
  while (digitalRead(pulsante) == LOW) {
    unsigned long durata = millis() - inizioPressione;
    if (durata > attesaPressione) {
      // Timeout: reset e uscita
      inizioPressione = millis();
      break;
    }
    if (durata > ritardoPressione) {
      // Pressione valida
      return true;
    }
  }
  // Se siamo usciti dal ciclo ma il pulsante era premuto
  return true;
}
