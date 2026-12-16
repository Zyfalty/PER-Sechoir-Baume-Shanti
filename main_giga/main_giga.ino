// ============================================================================
// ENIB 2026-2027
// PER MODULE - PROJET SECHOIR BAUME SHANTI
// Arduino GIGA R1 WiFi
// ============================================================================

// ============================================================================
// 1. BROCHES
// ============================================================================

// Boutons : INPUT_PULLUP, appuye = LOW
const int PIN_BTN_MANUEL = 22;
const int PIN_BTN_DESU   = 23;
const int PIN_BTN_VENT1  = 24;
const int PIN_BTN_VENT2  = 25;
const int PIN_BTN_VT1    = 26;
const int PIN_BTN_VT2    = 27;
const int PIN_BTN_V3     = 28;

// Actionneurs tout-ou-rien
const int PIN_DESU  = 30;
const int PIN_VENT1 = 31;
const int PIN_VENT2 = 32;
const int PIN_V3    = 35;

// Belimo VT1 et VT2 : commande 3 points
const int PIN_VT1_OUV  = 33;
const int PIN_VT1_FERM = 36;
const int PIN_VT2_OUV  = 34;
const int PIN_VT2_FERM = 37;


// ============================================================================
// 2. CONSTANTES
// ============================================================================

const float TSECHAGE_MIN = 20.0;
const float TSECHAGE_MAX = 35.0;
const float TLIM_DES = 5.0;

// Duree de mouvement Belimo pour 90 degres
const unsigned long DUREE_90_DEG_MS = 75000UL;

const float ANGLE_MAX = 90.0;
const float TOLERANCE_ANGLE = 0.5;

const float ANGLE_ETAT_1 = 0.0;
const float ANGLE_ETAT_2 = 45.0;
const float ANGLE_ETAT_3 = 90.0;

// Anti-rebond des boutons
const unsigned long ANTI_REBOND = 50;

// Communication CAN
// Can ids (link with other arduino cards via the longan module)
#define ARDUINO_GIGA_ID 1
#define BROADCAST_ID    2
#define DEFAULT_ID      4

// Debug mode
#define FCT_ID_DEBUG    0


// ============================================================================
// 3. ETATS ET STRUCTURES
// ============================================================================

enum Etat {
  ARRET,
  MANUEL,
  CIRCUIT_OUVERT,
  CIRCUIT_FERME
};

enum PosVanne3Voies {
  VANNE_XX,
  ETAT_1,
  ETAT_2,
  ETAT_3
};

struct Entrees {
  float T;
  float Text;
  float Tdes;
  float Tv1;
  float Tv2;
  bool mode_manuel;
};

struct Sorties {
  bool desu;
  bool vent1;
  bool vent2;
  PosVanne3Voies vt1;
  PosVanne3Voies vt2;
  bool v3;
};

struct MoteurVanne3Pts {
  int pin_ouv;
  int pin_ferm;
  float angle_actuel;
  float angle_cible;
  int direction;
  unsigned long derniere_maj;
};

struct BoutonDebounce {
  int pin;
  bool lecture_precedente;
  bool etat_stable;
  unsigned long dernier_changement;
};


// Prototype : annonce la fonction nom_etat() definie plus bas (section 12)
const char* nom_etat(Etat e);


// ============================================================================
// 4. VARIABLES GLOBALES
// ============================================================================

// Etat actuel de la machine
Etat etat = ARRET;

unsigned long entree_etat = 0;

// Chronometrage du cycle automatique (affichage uniquement :
// le mode auto fonctionne en continu, sans duree maximale)
unsigned long debut_cycle = 0;
bool cycle_auto_actif = false;

// Mode manuel memorise
bool mode_manuel = false;

// Etats memorises des actionneurs en mode manuel
bool commande_desu = false;
bool commande_vent1 = false;
bool commande_vent2 = false;
bool commande_v3 = false;

// Mesures provisoires en attendant la reception CAN
// TEST 1 : circuit ouvert attendu
// float can_Tdes = 25.0;
// float can_Tv1  = 25.0;
// float can_Tv2  = 25.0;
// float can_Text = 30.0;

// TEST 2 : circuit ferme attendu
// float can_Tdes = 25.0;
// float can_Tv1  = 25.0;
// float can_Tv2  = 25.0;
// float can_Text = 15.0;

// TEST 3 : ARRET attendu (moyenne hors plage 20-35)
// float can_Tdes = 10.0;
// float can_Tv1  = 10.0;
// float can_Tv2  = 10.0;
// float can_Text = 15.0;

// TEST 4 : mode manuel
// (valeurs de depart, modifiables ensuite avec : T Tdes Tv1 Tv2 Text)
float can_Tdes = 25.0;
float can_Tv1  = 25.0;
float can_Tv2  = 25.0;
float can_Text = 30.0;

// Boutons avec anti-rebond

BoutonDebounce btn_manuel = {
  PIN_BTN_MANUEL, HIGH, HIGH, 0
};

BoutonDebounce btn_desu = {
  PIN_BTN_DESU, HIGH, HIGH, 0
};

BoutonDebounce btn_vent1 = {
  PIN_BTN_VENT1, HIGH, HIGH, 0
};

BoutonDebounce btn_vent2 = {
  PIN_BTN_VENT2, HIGH, HIGH, 0
};

BoutonDebounce btn_vt1 = {
  PIN_BTN_VT1, HIGH, HIGH, 0
};

BoutonDebounce btn_vt2 = {
  PIN_BTN_VT2, HIGH, HIGH, 0
};

BoutonDebounce btn_v3 = {
  PIN_BTN_V3, HIGH, HIGH, 0
};


// Positions demandees manuellement
PosVanne3Voies position_manuelle_vt1 = ETAT_1;
PosVanne3Voies position_manuelle_vt2 = ETAT_1;


// Estimation des positions des vannes
MoteurVanne3Pts moteur_vt1 = {
  PIN_VT1_OUV, PIN_VT1_FERM, 0.0, 0.0, 0, 0
};

MoteurVanne3Pts moteur_vt2 = {
  PIN_VT2_OUV, PIN_VT2_FERM, 0.0, 0.0, 0, 0
};

// Communication CAN
unsigned int my_id = ARDUINO_GIGA_ID;
// set fct_id to the default value
// possible values are :
// 0×0 : test/debug
// 0×1 : ask for temperature and humidity (sent by Giga only)
// 0×2 : temperature and humidity are XX / XX (sent by Nano only)
// 0×3 : ask for new ID (sent by Nano only)
// 0×4 : give new ID (sent by Giga only)
// 0×5 : notify of new ID (sent by Nano only)
// 0x6 : notify of read value fail (sent by Nano only)
unsigned int fct_id = FCT_ID_DEBUG;

// Entrees
Entrees e = {0,0,0,0,0,true};


// ============================================================================
// 5. GESTION DES BOUTONS
// ============================================================================

// Actualise l'etat du bouton et detecte un nouvel appui
bool actualiser_bouton(BoutonDebounce &b) {

  bool lecture = digitalRead(b.pin);
  bool appui_detecte = false;

  if (lecture != b.lecture_precedente) {
    b.lecture_precedente = lecture;
    b.dernier_changement = millis();
  }

  if (millis() - b.dernier_changement >= ANTI_REBOND) {

    if (lecture != b.etat_stable) {

      b.etat_stable = lecture;

      if (b.etat_stable == LOW) {
        appui_detecte = true;
      }
    }
  }

  return appui_detecte;
}


// Retourne true une seule fois par nouvel appui stable
bool nouvel_appui(BoutonDebounce &b) {
  return actualiser_bouton(b);
}


// Activation / desactivation du mode manuel
void gerer_mode_manuel() {

  if (nouvel_appui(btn_manuel)) {

    mode_manuel = !mode_manuel;

    Serial.print("Mode manuel : ");
    Serial.println(mode_manuel ? "ACTIVE" : "DESACTIVE");
  }
}


// Selection successive des positions des vannes
PosVanne3Voies position_suivante(PosVanne3Voies position) {

  switch (position) {

    case ETAT_1:
      return ETAT_2;

    case ETAT_2:
      return ETAT_3;

    case ETAT_3:
      return ETAT_1;

    default:
      return ETAT_1;
  }
}


// Gestion des positions manuelles VT1 et VT2
void gerer_positions_manuelles() {

  if (nouvel_appui(btn_vt1)) {

    position_manuelle_vt1 =
      position_suivante(position_manuelle_vt1);
  }

  if (nouvel_appui(btn_vt2)) {

    position_manuelle_vt2 =
      position_suivante(position_manuelle_vt2);
  }
}


// Gestion des commandes manuelles par bascule
void gerer_commandes_manuelles() {

  // Lecture des boutons a chaque passage dans loop()
  bool appui_desu = nouvel_appui(btn_desu);
  bool appui_vent1 = nouvel_appui(btn_vent1);
  bool appui_vent2 = nouvel_appui(btn_vent2);
  bool appui_v3 = nouvel_appui(btn_v3);

  // Hors du mode manuel : toutes les commandes sont a OFF
  if (!mode_manuel) {

    commande_desu = false;
    commande_vent1 = false;
    commande_vent2 = false;
    commande_v3 = false;

    return;
  }

  // Un nouvel appui inverse l'etat de l'actionneur
  if (appui_desu) {
    commande_desu = !commande_desu;
  }

  if (appui_vent1) {
    commande_vent1 = !commande_vent1;
  }

  if (appui_vent2) {
    commande_vent2 = !commande_vent2;
  }

  if (appui_v3) {
    commande_v3 = !commande_v3;
  }
}


// ============================================================================
// 6. LECTURE DES CAPTEURS
// ============================================================================

interroger_capteurs(){
  fct_id = 1; // used to ask for read values

  unsigned char can_msg[14] = {0,0,0,0,0,0,0,0,0,0,0,0,0,0};

  can_msg[0] = my_id>>24;        // id3
  can_msg[1] = my_id>>16&0xff;   // id2
  can_msg[2] = my_id>>8&0xff;    // id1
  can_msg[3] = my_id&0xff;       // id0
    
  can_msg[6] = fct_id;

  // no data to send

  Serial1.write(can_msg,14);
}

Entrees interpreter_capteurs(char *buff) {
  // Extraire la temperature et l humidite

  // Valeurs provisoires en attendant le CAN
  e.Tdes = can_Tdes;
  e.Tv1  = can_Tv1;
  e.Tv2  = can_Tv2;
  e.Text = can_Text;

  // Moyenne des trois temperatures internes
  e.T = (e.Tdes + e.Tv1 + e.Tv2) / 3.0;

  e.mode_manuel = mode_manuel;

  return e;
}


// ============================================================================
// 6b. TEST - SAISIE DES TEMPERATURES PAR LE MONITEUR SERIE
// *** A RETIRER quand la reception CAN sera en place ***
//
// Format a taper :  T Tdes Tv1 Tv2 Text
// Exemple        :  T 25 25 25 15
// ============================================================================

void lire_commande_test() {

  // Rien recu : on ne fait rien
  if (Serial.available() == 0) {
    return;
  }

  // On ne traite que les lignes qui commencent par T
  char c = Serial.read();

  if (c != 'T' && c != 't') {
    return;
  }

  // Lecture des 4 temperatures, dans l'ordre
  can_Tdes = Serial.parseFloat();
  can_Tv1  = Serial.parseFloat();
  can_Tv2  = Serial.parseFloat();
  can_Text = Serial.parseFloat();

  // Confirmation dans le moniteur serie
  Serial.print("TEST : Tdes=");
  Serial.print(can_Tdes, 1);
  Serial.print(" Tv1=");
  Serial.print(can_Tv1, 1);
  Serial.print(" Tv2=");
  Serial.print(can_Tv2, 1);
  Serial.print(" Text=");
  Serial.println(can_Text, 1);
}


// ============================================================================
// 7. FONCTIONS UTILITAIRES
// ============================================================================

// Changement d'etat de la FSM
void changer(Etat nouveau) {

  // Debut d'un cycle automatique
  if (etat == ARRET &&
      (nouveau == CIRCUIT_OUVERT ||
       nouveau == CIRCUIT_FERME)) {

    debut_cycle = millis();
    cycle_auto_actif = true;
  }

  // Fin du cycle automatique ou retour a l'arret
  if (nouveau == ARRET) {
    cycle_auto_actif = false;
  }

  etat = nouveau;
  entree_etat = millis();

  Serial.print("Nouvel etat : ");
  Serial.println(nom_etat(etat));
}


// Verification de la plage de sechage
bool plage_ok(Entrees e) {
  return e.T > TSECHAGE_MIN && e.T < TSECHAGE_MAX;
}


// Verification de la temperature trop basse
bool trop_froid(Entrees e) {
  return e.T < TLIM_DES;
}


// Recherche de la temperature maximale
float max_des_3(float t1, float t2, float t3) {

  float resultat = t1;

  if (t2 > resultat) resultat = t2;
  if (t3 > resultat) resultat = t3;

  return resultat;
}


// Recherche de la temperature minimale
float min_des_3(float t1, float t2, float t3) {

  float resultat = t1;

  if (t2 < resultat) resultat = t2;
  if (t3 < resultat) resultat = t3;

  return resultat;
}


// Conversion position vers angle
float position_vers_angle(PosVanne3Voies pos) {

  switch (pos) {

    case ETAT_1:
      return ANGLE_ETAT_1;

    case ETAT_2:
      return ANGLE_ETAT_2;

    case ETAT_3:
      return ANGLE_ETAT_3;

    default:
      return -1.0;
  }
}


// ============================================================================
// 8. MACHINE A ETATS
// ============================================================================

void fsm_update(Entrees e) {

  switch (etat) {

    // ------------------------------------------------------------------------
    // ETAT ARRET
    // ------------------------------------------------------------------------

    case ARRET:

      // Passage en mode manuel
      if (e.mode_manuel &&
          plage_ok(e) &&
          !trop_froid(e)) {

        changer(MANUEL);
      }

      // Fonctionnement automatique
      else if (!e.mode_manuel &&
               plage_ok(e) &&
               !trop_froid(e)) {

        // Conditions du circuit ouvert
        if (e.Text > max_des_3(e.Tdes, e.Tv1, e.Tv2) &&
            e.Text > TLIM_DES) {

          changer(CIRCUIT_OUVERT);
        }

        // Sinon : circuit ferme
        else {

          changer(CIRCUIT_FERME);
        }
      }

      break;


    // ------------------------------------------------------------------------
    // ETAT MANUEL
    // ------------------------------------------------------------------------

    case MANUEL:

      // Sortie du mode manuel si :
      // - mode manuel desactive
      // - temperature hors plage
      // - temperature trop basse

      if (!e.mode_manuel ||
          !plage_ok(e) ||
          trop_froid(e)) {

        changer(ARRET);
      }

      break;


    // ------------------------------------------------------------------------
    // ETAT CIRCUIT OUVERT
    // ------------------------------------------------------------------------

    case CIRCUIT_OUVERT:

      // Conditions d'arret : activation du mode manuel ou probleme
      // de temperature (mode auto en continu, sans duree maximale)
      if (e.mode_manuel ||
          trop_froid(e) ||
          !plage_ok(e)) {

        changer(ARRET);
      }

      // Passage au circuit ferme
      else if (e.Text <
               min_des_3(e.Tdes, e.Tv1, e.Tv2)) {

        changer(CIRCUIT_FERME);
      }

      break;


    // ------------------------------------------------------------------------
    // ETAT CIRCUIT FERME
    // ------------------------------------------------------------------------

    case CIRCUIT_FERME:

      // Conditions d'arret : activation du mode manuel ou probleme
      // de temperature (mode auto en continu, sans duree maximale)
      if (e.mode_manuel ||
          trop_froid(e) ||
          !plage_ok(e)) {

        changer(ARRET);
      }

      // Passage au circuit ouvert
      else if (e.Text >
               max_des_3(e.Tdes, e.Tv1, e.Tv2) &&
               e.Text > TLIM_DES) {

        changer(CIRCUIT_OUVERT);
      }

      break;
  }
}


// ============================================================================
// 9. CALCUL DES SORTIES
// ============================================================================

Sorties sorties_selon_etat(Etat etat_courant, Sorties manuel) {

  switch (etat_courant) {

    // ------------------------------------------------------------------------
    // ARRET : tous les actionneurs a l'arret
    // ------------------------------------------------------------------------

    case ARRET:

      return {
        false,
        false,
        false,
        VANNE_XX,
        VANNE_XX,
        false
      };


    // ------------------------------------------------------------------------
    // MANUEL : sorties issues des commandes manuelles
    // ------------------------------------------------------------------------

    case MANUEL:

      return manuel;


    // ------------------------------------------------------------------------
    // CIRCUIT OUVERT
    // ------------------------------------------------------------------------

    case CIRCUIT_OUVERT:

      return {
        false,   // DESU
        true,    // VENT1
        true,    // VENT2
        ETAT_1,  // VT1 : 0 degre
        ETAT_2,  // VT2 : 45 degres
        true     // V3
      };


    // ------------------------------------------------------------------------
    // CIRCUIT FERME
    // ------------------------------------------------------------------------

    case CIRCUIT_FERME:

      return {
        true,    // DESU
        true,    // VENT1
        true,    // VENT2
        ETAT_2,  // VT1 : 45 degres
        ETAT_3,  // VT2 : 90 degres
        false    // V3
      };


    default:

      return {
        false,
        false,
        false,
        VANNE_XX,
        VANNE_XX,
        false
      };
  }
}


// ============================================================================
// 10. PILOTAGE DES VANNES BELIMO
// ============================================================================

void piloter_vanne_3pts(
  MoteurVanne3Pts &m,
  PosVanne3Voies pos_demandee
) {

  unsigned long maintenant = millis();

  if (m.derniere_maj == 0) {
    m.derniere_maj = maintenant;
  }

  unsigned long dt = maintenant - m.derniere_maj;
  m.derniere_maj = maintenant;


  // Mise a jour de l'angle estime
  if (m.direction != 0 && dt > 0) {

    float delta_angle =
      ((float)dt / (float)DUREE_90_DEG_MS) * ANGLE_MAX;

    m.angle_actuel += m.direction * delta_angle;

    if (m.angle_actuel > ANGLE_MAX) {
      m.angle_actuel = ANGLE_MAX;
    }

    if (m.angle_actuel < 0.0) {
      m.angle_actuel = 0.0;
    }
  }


  // Etat ARRET : aucun mouvement commande
  if (pos_demandee == VANNE_XX) {

    m.direction = 0;

    digitalWrite(m.pin_ouv, LOW);
    digitalWrite(m.pin_ferm, LOW);

    return;
  }


  m.angle_cible = position_vers_angle(pos_demandee);

  float erreur = m.angle_cible - m.angle_actuel;


  // Mouvement vers l'ouverture
  if (erreur > TOLERANCE_ANGLE) {

    // Interverrouillage logiciel
    digitalWrite(m.pin_ferm, LOW);
    digitalWrite(m.pin_ouv, HIGH);

    m.direction = 1;
  }


  // Mouvement vers la fermeture
  else if (erreur < -TOLERANCE_ANGLE) {

    // Interverrouillage logiciel
    digitalWrite(m.pin_ouv, LOW);
    digitalWrite(m.pin_ferm, HIGH);

    m.direction = -1;
  }


  // Position cible atteinte
  else {

    m.direction = 0;
    m.angle_actuel = m.angle_cible;

    digitalWrite(m.pin_ouv, LOW);
    digitalWrite(m.pin_ferm, LOW);
  }
}


// ============================================================================
// 11. APPLICATION DES SORTIES
// ============================================================================

void appliquer(Sorties s) {

  digitalWrite(PIN_DESU, s.desu ? HIGH : LOW);
  digitalWrite(PIN_VENT1, s.vent1 ? HIGH : LOW);
  digitalWrite(PIN_VENT2, s.vent2 ? HIGH : LOW);
  digitalWrite(PIN_V3, s.v3 ? HIGH : LOW);

  piloter_vanne_3pts(moteur_vt1, s.vt1);
  piloter_vanne_3pts(moteur_vt2, s.vt2);
}


// ============================================================================
// 12. AFFICHAGE SERIE
// ============================================================================

const char* nom_etat(Etat e) {

  switch (e) {

    case ARRET:
      return "ARRET";

    case MANUEL:
      return "MANUEL";

    case CIRCUIT_OUVERT:
      return "CIRCUIT_OUVERT";

    case CIRCUIT_FERME:
      return "CIRCUIT_FERME";

    default:
      return "ETAT_INCONNU";
  }
}


void afficher(Entrees e, Sorties s) {

  Serial.print("Etat : ");
  Serial.print(nom_etat(etat));

  Serial.print(" | Mode manuel : ");
  Serial.print(mode_manuel);

  Serial.print(" | T : ");
  Serial.print(e.T, 1);

  Serial.print(" | Text : ");
  Serial.print(e.Text, 1);

  Serial.print(" | DESU : ");
  Serial.print(s.desu);

  Serial.print(" | VENT1 : ");
  Serial.print(s.vent1);

  Serial.print(" | VENT2 : ");
  Serial.print(s.vent2);

  Serial.print(" | VT1 : ");
  Serial.print(moteur_vt1.angle_actuel, 1);
  Serial.print("/");
  Serial.print(moteur_vt1.angle_cible, 1);

  Serial.print(" | VT2 : ");
  Serial.print(moteur_vt2.angle_actuel, 1);
  Serial.print("/");
  Serial.print(moteur_vt2.angle_cible, 1);

  Serial.print(" | V3 : ");
  Serial.print(s.v3);

  if (cycle_auto_actif) {

    Serial.print(" | Temps cycle (s) : ");
    Serial.print((millis() - debut_cycle) / 1000);
  }

  Serial.println();
}


// ============================================================================
// 13. INITIALISATION DES BOUTONS
// ============================================================================

void initialiser_bouton(BoutonDebounce &b) {

  b.lecture_precedente = digitalRead(b.pin);
  b.etat_stable = b.lecture_precedente;
  b.dernier_changement = millis();
}


// ============================================================================
// 14. SETUP
// ============================================================================

void setup() {

  Serial.begin(115200);

  // init UART baudrate to 9600
  Serial1.begin(9600);
  // setup longan parameters
  Serial1.print("+++");                        // init config mode
  delay(50);
  Serial1.println("AT+C=08");                  // set CAN baud rate to '08' => 50k/s
  delay(50);
  Serial1.println("AT+Q");                     // switch back to normal mode
  delay(50);

  // --------------------------------------------------------------------------
  // Initialisation des boutons
  // --------------------------------------------------------------------------

  pinMode(PIN_BTN_MANUEL, INPUT_PULLUP);
  pinMode(PIN_BTN_DESU, INPUT_PULLUP);
  pinMode(PIN_BTN_VENT1, INPUT_PULLUP);
  pinMode(PIN_BTN_VENT2, INPUT_PULLUP);
  pinMode(PIN_BTN_VT1, INPUT_PULLUP);
  pinMode(PIN_BTN_VT2, INPUT_PULLUP);
  pinMode(PIN_BTN_V3, INPUT_PULLUP);


  // --------------------------------------------------------------------------
  // Initialisation des actionneurs
  // --------------------------------------------------------------------------

  pinMode(PIN_DESU, OUTPUT);
  pinMode(PIN_VENT1, OUTPUT);
  pinMode(PIN_VENT2, OUTPUT);
  pinMode(PIN_V3, OUTPUT);

  pinMode(PIN_VT1_OUV, OUTPUT);
  pinMode(PIN_VT1_FERM, OUTPUT);
  pinMode(PIN_VT2_OUV, OUTPUT);
  pinMode(PIN_VT2_FERM, OUTPUT);


  // --------------------------------------------------------------------------
  // Mise a l'arret initiale
  // --------------------------------------------------------------------------

  digitalWrite(PIN_DESU, LOW);
  digitalWrite(PIN_VENT1, LOW);
  digitalWrite(PIN_VENT2, LOW);
  digitalWrite(PIN_V3, LOW);

  digitalWrite(PIN_VT1_OUV, LOW);
  digitalWrite(PIN_VT1_FERM, LOW);
  digitalWrite(PIN_VT2_OUV, LOW);
  digitalWrite(PIN_VT2_FERM, LOW);


  // --------------------------------------------------------------------------
  // Initialisation anti-rebond des sept boutons
  // --------------------------------------------------------------------------

  initialiser_bouton(btn_manuel);
  initialiser_bouton(btn_desu);
  initialiser_bouton(btn_vent1);
  initialiser_bouton(btn_vent2);
  initialiser_bouton(btn_vt1);
  initialiser_bouton(btn_vt2);
  initialiser_bouton(btn_v3);


  // --------------------------------------------------------------------------
  // Initialisation de la FSM
  // --------------------------------------------------------------------------

  changer(ARRET);

  Serial.println("Systeme Sechoir Baume Shanti initialise.");
}


// ============================================================================
// 15. LOOP
// ============================================================================

void loop() {

  // 1. Gestion du mode manuel
  gerer_mode_manuel();


  // 2. Gestion des commandes manuelles par bascule
  gerer_commandes_manuelles();


  // 3. Gestion des positions manuelles des vannes
  gerer_positions_manuelles();


  // 4. Lecture des temperatures
  lire_commande_test();   // TEST - A RETIRER avec le CAN
  interroger_capteurs();
  Entrees e = interpreter_capteurs();


  // 5. Preparation des sorties manuelles
  Sorties manuel;

  manuel.desu = commande_desu;
  manuel.vent1 = commande_vent1;
  manuel.vent2 = commande_vent2;
  manuel.v3 = commande_v3;

  manuel.vt1 = mode_manuel
    ? position_manuelle_vt1
    : VANNE_XX;

  manuel.vt2 = mode_manuel
    ? position_manuelle_vt2
    : VANNE_XX;


  // 6. Mise a jour de la FSM
  fsm_update(e);


  // 7. Calcul des sorties selon l'etat courant
  Sorties s = sorties_selon_etat(etat, manuel);


  // 8. Application des sorties aux actionneurs
  appliquer(s);


  // 9. Affichage serie toutes les secondes
  static unsigned long dernier_affichage = 0;

  if (millis() - dernier_affichage >= 1000) {

    dernier_affichage = millis();

    afficher(e, s);
  }

  // Reception CAN
  int len = 0;
  unsigned char dta[20];
  unsigned char buff[7];

  while (Serial1.available() > 0) {
    dta[len++] = Serial1.read();
    if (len==12){
      break;
    }
  }
  // operations on received data to determine received cmde
  if (len==12){  // just to safeguard
    // extract the fct_id
    unsigned int fct_to_call = dta[4];
    // store the content of the message in a buffer
    for(int i=0; i<7; i++){
      buff[i] = dta[i+4];
    }
    // use appropriate function
    switch(fct_to_call){
      // 0×0 : test/debug => nothing to do
      // 0x1 : 0×1 : ask for temperature and humidity (sent by Giga only) => should not be received
      case 0x2 : // temperature and humidity are XX / XX (sent by Nano only)
        e =
        break;
      case 0x3 : // ask for new ID (sent by Nano only)
        break;
      // 0x4 : 0×4 : give new ID (sent by Giga only) => should not be received
      // 0x5 : 0×5 : notify of new ID (sent by Nano only) => should not be received
      case 0x6 : // notify of read value fail (sent by Nano only)
        break;
    }
  }
}
