
// ============================================================================
// ENIB 2026-2027
// PER MODULE - PROJET SECHOIR BAUME SHANTI
// Arduino GIGA R1 WiFi
// ============================================================================

// ============================================================================
// 1. BROCHES
// ============================================================================

// Boutons : INPUT_PULLUP, appuyé = LOW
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

const unsigned long TPS_MAX = 3600000UL; // 1 heure par cycle

const unsigned long DUREE_90_DEG_MS = 75000UL;
const float ANGLE_MAX = 90.0;
const float TOLERANCE_ANGLE = 0.5;

const float ANGLE_ETAT_1 = 0.0;
const float ANGLE_ETAT_2 = 45.0;
const float ANGLE_ETAT_3 = 90.0;

const unsigned long ANTI_REBOND = 50;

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

// Gestion anti-rebond d'un bouton
struct BoutonDebounce {
  int pin;
  bool lecture_precedente;
  bool etat_stable;
  unsigned long dernier_changement;
};

// ============================================================================
// 4. VARIABLES GLOBALES
// ============================================================================

Etat etat = ARRET;

unsigned long entree_etat = 0;

// Chronométrage du cycle automatique
unsigned long debut_cycle = 0;
bool cycle_auto_actif = false;

// Mode manuel mémorisé
bool mode_manuel = false;

// Mesures provisoires en attendant la réception CAN
float can_Tdes = 0.0;
float can_Tv1  = 0.0;
float can_Tv2  = 0.0;
float can_Text = 0.0;

// Boutons avec anti-rebond
BoutonDebounce btn_manuel = {
  PIN_BTN_MANUEL, HIGH, HIGH, 0
};

BoutonDebounce btn_vt1 = {
  PIN_BTN_VT1, HIGH, HIGH, 0
};

BoutonDebounce btn_vt2 = {
  PIN_BTN_VT2, HIGH, HIGH, 0
};

// Positions demandées manuellement
PosVanne3Voies position_manuelle_vt1 = ETAT_1;
PosVanne3Voies position_manuelle_vt2 = ETAT_1;

// Estimation des positions des vannes
MoteurVanne3Pts moteur_vt1 = {
  PIN_VT1_OUV, PIN_VT1_FERM, 0.0, 0.0, 0, 0
};

MoteurVanne3Pts moteur_vt2 = {
  PIN_VT2_OUV, PIN_VT2_FERM, 0.0, 0.0, 0, 0
};

// ============================================================================
// 5. GESTION DES BOUTONS
// ============================================================================

// Retourne true une seule fois par nouvel appui stable
bool nouvel_appui(BoutonDebounce &b) {

  bool lecture = digitalRead(b.pin);

  if (lecture != b.lecture_precedente) {
    b.lecture_precedente = lecture;
    b.dernier_changement = millis();
  }

  if (millis() - b.dernier_changement >= ANTI_REBOND) {

    if (lecture != b.etat_stable) {

      b.etat_stable = lecture;

      if (b.etat_stable == LOW) {
        return true;
      }
    }
  }

  return false;
}

// Lecture d'un bouton momentané
bool bouton(int pin) {
  return digitalRead(pin) == LOW;
}

// Activation / désactivation du mode manuel
void gerer_mode_manuel() {

  if (nouvel_appui(btn_manuel)) {

    mode_manuel = !mode_manuel;

    Serial.print("Mode manuel : ");
    Serial.println(mode_manuel ? "ACTIVE" : "DESACTIVE");
  }
}

// Sélection successive des positions des vannes
PosVanne3Voies position_suivante(PosVanne3Voies position) {

  switch (position) {

    case ETAT_1: return ETAT_2;
    case ETAT_2: return ETAT_3;
    case ETAT_3: return ETAT_1;

    default: return ETAT_1;
  }
}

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

// ============================================================================
// 6. LECTURE DES CAPTEURS
// ============================================================================

Entrees lire_capteurs() {

  Entrees e;

  e.Tdes = can_Tdes;
  e.Tv1  = can_Tv1;
  e.Tv2  = can_Tv2;
  e.Text = can_Text;

  e.T = (e.Tdes + e.Tv1 + e.Tv2) / 3.0;

  e.mode_manuel = mode_manuel;

  return e;
}

// ============================================================================
// 7. FONCTIONS UTILITAIRES
// ============================================================================

void changer(Etat nouveau) {

  // Début d'un cycle automatique
  if (etat == ARRET &&
      (nouveau == CIRCUIT_OUVERT || nouveau == CIRCUIT_FERME)) {

    debut_cycle = millis();
    cycle_auto_actif = true;
  }

  // Fin du cycle automatique ou retour à l'arrêt
  if (nouveau == ARRET) {
    cycle_auto_actif = false;
  }

  etat = nouveau;
  entree_etat = millis();
}

bool plage_ok(Entrees e) {
  return e.T > TSECHAGE_MIN && e.T < TSECHAGE_MAX;
}

bool trop_froid(Entrees e) {
  return e.T < TLIM_DES;
}

bool tps_ecoule() {

  if (!cycle_auto_actif) {
    return false;
  }

  return millis() - debut_cycle >= TPS_MAX;
}

float max_des_3(float t1, float t2, float t3) {

  float resultat = t1;

  if (t2 > resultat) resultat = t2;
  if (t3 > resultat) resultat = t3;

  return resultat;
}

float min_des_3(float t1, float t2, float t3) {

  float resultat = t1;

  if (t2 < resultat) resultat = t2;
  if (t3 < resultat) resultat = t3;

  return resultat;
}

float position_vers_angle(PosVanne3Voies pos) {

  switch (pos) {

    case ETAT_1: return ANGLE_ETAT_1;
    case ETAT_2: return ANGLE_ETAT_2;
    case ETAT_3: return ANGLE_ETAT_3;

    default: return -1.0;
  }
}

// ============================================================================
// 8. MACHINE A ETATS
// ============================================================================

void fsm_update(Entrees e) {

  switch (etat) {

    case ARRET:

      if (e.mode_manuel && plage_ok(e) && !trop_froid(e)) {

        changer(MANUEL);
      }

      else if (!e.mode_manuel &&
               plage_ok(e) &&
               !trop_froid(e)) {

        if (e.Text > max_des_3(e.Tdes, e.Tv1, e.Tv2) &&
            e.Text > TLIM_DES) {

          changer(CIRCUIT_OUVERT);
        }

        else {

          changer(CIRCUIT_FERME);
        }
      }

      break;


    case MANUEL:

      if (!e.mode_manuel ||
          !plage_ok(e) ||
          trop_froid(e)) {

        changer(ARRET);
      }

      break;


    case CIRCUIT_OUVERT:

      if (trop_froid(e) ||
          !plage_ok(e) ||
          tps_ecoule()) {

        changer(ARRET);
      }

      else if (e.Text < min_des_3(e.Tdes, e.Tv1, e.Tv2)) {

        changer(CIRCUIT_FERME);
      }

      break;


    case CIRCUIT_FERME:

      if (trop_froid(e) ||
          !plage_ok(e) ||
          tps_ecoule()) {

        changer(ARRET);
      }

      else if (e.Text > max_des_3(e.Tdes, e.Tv1, e.Tv2) &&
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

    case ARRET:
      return {
        false, false, false,
        VANNE_XX, VANNE_XX, false
      };

    case MANUEL:
      return manuel;

    case CIRCUIT_OUVERT:
      return {
        false, true, true,
        ETAT_1, ETAT_2, true
      };

    case CIRCUIT_FERME:
      return {
        true, true, true,
        ETAT_2, ETAT_3, false
      };

    default:
      return {
        false, false, false,
        VANNE_XX, VANNE_XX, false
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

  // Mise à jour de l'angle estimé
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

  // Etat ARRET : aucun mouvement commandé
  if (pos_demandee == VANNE_XX) {

    m.direction = 0;

    digitalWrite(m.pin_ouv, LOW);
    digitalWrite(m.pin_ferm, LOW);

    return;
  }

  m.angle_cible = position_vers_angle(pos_demandee);

  float erreur = m.angle_cible - m.angle_actuel;

  if (erreur > TOLERANCE_ANGLE) {

    // Vers 90 degrés
    digitalWrite(m.pin_ferm, LOW);
    digitalWrite(m.pin_ouv, HIGH);

    m.direction = 1;
  }

  else if (erreur < -TOLERANCE_ANGLE) {

    // Vers 0 degré
    digitalWrite(m.pin_ouv, LOW);
    digitalWrite(m.pin_ferm, HIGH);

    m.direction = -1;
  }

  else {

    // Position cible atteinte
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

    case ARRET: return "ARRET";
    case MANUEL: return "MANUEL";
    case CIRCUIT_OUVERT: return "CIRCUIT_OUVERT";
    case CIRCUIT_FERME: return "CIRCUIT_FERME";

    default: return "ETAT_INCONNU";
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
// 13. SETUP
// ============================================================================

void setup() {

  Serial.begin(115200);

  // Boutons
  pinMode(PIN_BTN_MANUEL, INPUT_PULLUP);
  pinMode(PIN_BTN_DESU, INPUT_PULLUP);
  pinMode(PIN_BTN_VENT1, INPUT_PULLUP);
  pinMode(PIN_BTN_VENT2, INPUT_PULLUP);
  pinMode(PIN_BTN_VT1, INPUT_PULLUP);
  pinMode(PIN_BTN_VT2, INPUT_PULLUP);
  pinMode(PIN_BTN_V3, INPUT_PULLUP);

  // Actionneurs
  pinMode(PIN_DESU, OUTPUT);
  pinMode(PIN_VENT1, OUTPUT);
  pinMode(PIN_VENT2, OUTPUT);
  pinMode(PIN_V3, OUTPUT);

  pinMode(PIN_VT1_OUV, OUTPUT);
  pinMode(PIN_VT1_FERM, OUTPUT);
  pinMode(PIN_VT2_OUV, OUTPUT);
  pinMode(PIN_VT2_FERM, OUTPUT);

  // Mise à l'arrêt initiale
  digitalWrite(PIN_DESU, LOW);
  digitalWrite(PIN_VENT1, LOW);
  digitalWrite(PIN_VENT2, LOW);
  digitalWrite(PIN_V3, LOW);

  digitalWrite(PIN_VT1_OUV, LOW);
  digitalWrite(PIN_VT1_FERM, LOW);
  digitalWrite(PIN_VT2_OUV, LOW);
  digitalWrite(PIN_VT2_FERM, LOW);

  // Initialisation des boutons
  btn_manuel.lecture_precedente = digitalRead(PIN_BTN_MANUEL);
  btn_manuel.etat_stable = btn_manuel.lecture_precedente;

  btn_vt1.lecture_precedente = digitalRead(PIN_BTN_VT1);
  btn_vt1.etat_stable = btn_vt1.lecture_precedente;

  btn_vt2.lecture_precedente = digitalRead(PIN_BTN_VT2);
  btn_vt2.etat_stable = btn_vt2.lecture_precedente;

  changer(ARRET);

  Serial.println("Systeme Sechoir Baume Shanti initialise.");
}

// ============================================================================
// 14. LOOP
// ============================================================================

void loop() {

  // 1. Gestion du mode manuel
  gerer_mode_manuel();

  // 2. Gestion des positions manuelles des vannes
  gerer_positions_manuelles();

  // 3. Lecture des températures
  Entrees e = lire_capteurs();

  // 4. Lecture des boutons des actionneurs
  Sorties manuel;

  manuel.desu = bouton(PIN_BTN_DESU);
  manuel.vent1 = bouton(PIN_BTN_VENT1);
  manuel.vent2 = bouton(PIN_BTN_VENT2);
  manuel.v3 = bouton(PIN_BTN_V3);

  manuel.vt1 = mode_manuel
    ? position_manuelle_vt1
    : VANNE_XX;

  manuel.vt2 = mode_manuel
    ? position_manuelle_vt2
    : VANNE_XX;

  // 5. Mise à jour de la FSM
  fsm_update(e);

  // 6. Calcul des sorties
  Sorties s = sorties_selon_etat(etat, manuel);

  // 7. Application aux actionneurs
  appliquer(s);

  // 8. Affichage série toutes les secondes
  static unsigned long dernier_affichage = 0;

  if (millis() - dernier_affichage >= 1000) {

    dernier_affichage = millis();

    afficher(e, s);
  }
}
