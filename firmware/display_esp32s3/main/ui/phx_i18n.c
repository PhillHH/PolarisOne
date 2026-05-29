/*
 * Phoenix UI i18n — clean-room.
 *
 * Translations are intentionally clinical/operator-facing strings
 * chosen for the Phoenix device. They are not derived from any
 * vendor UI text.
 */

#include "phx_i18n.h"

#include <string.h>

static const char *s_strings[PHX_STR_COUNT][PHX_LOCALE_COUNT] = {
    /*                       en              de              fr              es              pl */
    [PHX_STR_BOOT]              = {"Starting",   "Starte",       "Démarrage",   "Iniciando",   "Uruchamianie"},
    [PHX_STR_IDLE]              = {"Ready",      "Bereit",       "Prêt",        "Listo",       "Gotowy"},
    [PHX_STR_INSERT_CARTRIDGE]  = {"Insert cartridge", "Kassette einlegen", "Insérer cartouche", "Inserte cartucho", "Włóż kasetę"},
    [PHX_STR_READING_CARTRIDGE] = {"Reading cartridge", "Kassette lesen", "Lecture cartouche", "Leyendo cartucho", "Odczytuję kasetę"},
    [PHX_STR_APPLY_SAMPLE]      = {"Apply sample",  "Probe auftragen", "Appliquer échantillon", "Aplicar muestra", "Nałóż próbkę"},
    [PHX_STR_MEASURING]         = {"Measuring",    "Messung läuft", "Mesure en cours", "Midiendo", "Pomiar"},
    [PHX_STR_DONE]              = {"Done",         "Fertig",       "Terminé",     "Hecho",        "Gotowe"},
    [PHX_STR_RESULT_POSITIVE]   = {"Positive",     "Positiv",      "Positif",     "Positivo",     "Pozytywny"},
    [PHX_STR_RESULT_NEGATIVE]   = {"Negative",     "Negativ",      "Négatif",     "Negativo",     "Negatywny"},
    [PHX_STR_ERROR_GENERIC]     = {"Error",        "Fehler",       "Erreur",      "Error",        "Błąd"},
    [PHX_STR_ERROR_NO_CONTROL]  = {"Control line missing", "Kontrollinie fehlt", "Ligne contrôle manquante", "Falta línea de control", "Brak linii kontrolnej"},
    [PHX_STR_ERROR_LOW_BATTERY] = {"Low battery",  "Akku schwach", "Batterie faible", "Batería baja", "Niski poziom baterii"},
    [PHX_STR_CARTRIDGE_EXPIRED] = {"Cartridge expired", "Kassette abgelaufen", "Cartouche périmée", "Cartucho caducado", "Kaseta przeterminowana"},
    [PHX_STR_FIRMWARE_UPDATE]   = {"Updating firmware", "Firmware-Update", "Mise à jour firmware", "Actualizando firmware", "Aktualizacja firmware"},
    [PHX_STR_PLEASE_WAIT]       = {"Please wait", "Bitte warten", "Veuillez patienter", "Por favor espere", "Proszę czekać"},
};

static phx_locale_t s_locale = PHX_LOCALE_EN;

void phx_i18n_set_locale(phx_locale_t locale) {
    if (locale < PHX_LOCALE_COUNT) s_locale = locale;
}

phx_locale_t phx_i18n_get_locale(void) { return s_locale; }

const char *phx_i18n_get(phx_str_id_t id) {
    if (id >= PHX_STR_COUNT) return "";
    const char *s = s_strings[id][s_locale];
    if (!s) s = s_strings[id][PHX_LOCALE_EN]; /* fall back to English */
    return s ? s : "";
}

const char *phx_i18n_locale_str(phx_locale_t l) {
    switch (l) {
        case PHX_LOCALE_EN: return "en";
        case PHX_LOCALE_DE: return "de";
        case PHX_LOCALE_FR: return "fr";
        case PHX_LOCALE_ES: return "es";
        case PHX_LOCALE_PL: return "pl";
        default:            return "en";
    }
}

phx_locale_t phx_i18n_locale_from_code(const char *code) {
    if (!code) return PHX_LOCALE_EN;
    if (strncmp(code, "de", 2) == 0) return PHX_LOCALE_DE;
    if (strncmp(code, "fr", 2) == 0) return PHX_LOCALE_FR;
    if (strncmp(code, "es", 2) == 0) return PHX_LOCALE_ES;
    if (strncmp(code, "pl", 2) == 0) return PHX_LOCALE_PL;
    return PHX_LOCALE_EN;
}
