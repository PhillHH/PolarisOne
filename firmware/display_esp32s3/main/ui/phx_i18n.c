/*
 * Phoenix UI i18n — clean-room.
 *
 * Translations are intentionally clinical/operator-facing strings chosen
 * for the Phoenix/Polaris firmware. They are not derived from any vendor
 * UI text. Final release still needs human translation review and a font
 * pack that covers CJK, Cyrillic, Greek, and Arabic glyphs.
 */

#include "phx_i18n.h"
#include "phoenix_locales.h"

#include <stddef.h>
#include <string.h>

typedef struct {
    const char *code;
    bool rtl;
    const char *text[PHX_STR_COUNT];
} phx_locale_entry_t;

#define PHX_TX(boot, idle, insert, reading, sample, measuring, done, pos, neg, err, no_ctrl, low_batt, expired, update, wait, start, calibrate, status, settings, unavailable, no_action) \
    { boot, idle, insert, reading, sample, measuring, done, pos, neg, err, no_ctrl, low_batt, expired, update, wait, start, calibrate, status, settings, unavailable, no_action }

static const phx_locale_entry_t s_locales[PHX_LOCALE_COUNT] = {
    [PHX_LOCALE_EN] = { "en", false, PHX_TX(
        "Starting", "Ready", "Insert cartridge", "Reading cartridge",
        "Apply sample", "Measuring", "Done", "Positive", "Negative",
        "Error", "Control line missing", "Low battery", "Cartridge expired",
        "Updating firmware", "Please wait", "Start", "Calibrate", "Status",
        "Settings", "Unavailable", "No action") },
    [PHX_LOCALE_DE] = { "de", false, PHX_TX(
        "Starte", "Bereit", "Kassette einlegen", "Kassette lesen",
        "Probe auftragen", "Messung läuft", "Fertig", "Positiv", "Negativ",
        "Fehler", "Kontrolllinie fehlt", "Akku schwach", "Kassette abgelaufen",
        "Firmware wird aktualisiert", "Bitte warten", "Start", "Kalibrieren",
        "Status", "Einstellungen", "Nicht verfügbar", "Keine Aktion") },
    [PHX_LOCALE_FR] = { "fr", false, PHX_TX(
        "Démarrage", "Prêt", "Insérer cartouche", "Lecture cartouche",
        "Appliquer échantillon", "Mesure en cours", "Terminé", "Positif",
        "Négatif", "Erreur", "Ligne de contrôle absente", "Batterie faible",
        "Cartouche périmée", "Mise à jour firmware", "Veuillez patienter",
        "Démarrer", "Étalonner", "État", "Paramètres", "Indisponible",
        "Aucune action") },
    [PHX_LOCALE_ES] = { "es", false, PHX_TX(
        "Iniciando", "Listo", "Insertar cartucho", "Leyendo cartucho",
        "Aplicar muestra", "Midiendo", "Hecho", "Positivo", "Negativo",
        "Error", "Falta línea de control", "Batería baja", "Cartucho caducado",
        "Actualizando firmware", "Espere", "Inicio", "Calibrar", "Estado",
        "Ajustes", "No disponible", "Sin acción") },
    [PHX_LOCALE_IT] = { "it", false, PHX_TX(
        "Avvio", "Pronto", "Inserire cartuccia", "Lettura cartuccia",
        "Applicare campione", "Misurazione", "Fatto", "Positivo", "Negativo",
        "Errore", "Linea di controllo assente", "Batteria scarica",
        "Cartuccia scaduta", "Aggiornamento firmware", "Attendere", "Avvia",
        "Calibra", "Stato", "Impostazioni", "Non disponibile",
        "Nessuna azione") },
    [PHX_LOCALE_PT] = { "pt", false, PHX_TX(
        "A iniciar", "Pronto", "Inserir cartucho", "A ler cartucho",
        "Aplicar amostra", "A medir", "Concluído", "Positivo", "Negativo",
        "Erro", "Linha de controlo em falta", "Bateria fraca",
        "Cartucho expirado", "A atualizar firmware", "Aguarde", "Iniciar",
        "Calibrar", "Estado", "Definições", "Indisponível", "Sem ação") },
    [PHX_LOCALE_NL] = { "nl", false, PHX_TX(
        "Starten", "Gereed", "Cassette plaatsen", "Cassette lezen",
        "Monster aanbrengen", "Meten", "Klaar", "Positief", "Negatief",
        "Fout", "Controlelijn ontbreekt", "Batterij bijna leeg",
        "Cassette verlopen", "Firmware bijwerken", "Even wachten", "Start",
        "Kalibreren", "Status", "Instellingen", "Niet beschikbaar",
        "Geen actie") },
    [PHX_LOCALE_PL] = { "pl", false, PHX_TX(
        "Uruchamianie", "Gotowy", "Włóż kasetę", "Odczytuję kasetę",
        "Nałóż próbkę", "Pomiar", "Gotowe", "Pozytywny", "Negatywny",
        "Błąd", "Brak linii kontrolnej", "Niski poziom baterii",
        "Kaseta przeterminowana", "Aktualizacja firmware", "Proszę czekać",
        "Start", "Kalibracja", "Status", "Ustawienia", "Niedostępne",
        "Brak akcji") },
    [PHX_LOCALE_CS] = { "cs", false, PHX_TX(
        "Spouštění", "Připraveno", "Vložte kazetu", "Čtení kazety",
        "Naneste vzorek", "Měření", "Hotovo", "Pozitivní", "Negativní",
        "Chyba", "Chybí kontrolní čára", "Slabá baterie", "Kazeta expirovala",
        "Aktualizace firmwaru", "Čekejte", "Start", "Kalibrovat", "Stav",
        "Nastavení", "Nedostupné", "Žádná akce") },
    [PHX_LOCALE_SK] = { "sk", false, PHX_TX(
        "Spúšťanie", "Pripravené", "Vložte kazetu", "Čítanie kazety",
        "Naneste vzorku", "Meranie", "Hotovo", "Pozitívny", "Negatívny",
        "Chyba", "Chýba kontrolná čiara", "Slabá batéria",
        "Kazeta exspirovala", "Aktualizácia firmvéru", "Čakajte", "Štart",
        "Kalibrovať", "Stav", "Nastavenia", "Nedostupné", "Žiadna akcia") },
    [PHX_LOCALE_SL] = { "sl", false, PHX_TX(
        "Zagon", "Pripravljen", "Vstavite kaseto", "Branje kasete",
        "Nanesite vzorec", "Merjenje", "Končano", "Pozitivno", "Negativno",
        "Napaka", "Kontrolna črta manjka", "Nizka baterija", "Kaseta je potekla",
        "Posodobitev vdelane programske opreme", "Počakajte", "Začni", "Umeri",
        "Stanje", "Nastavitve", "Ni na voljo", "Brez dejanja") },
    [PHX_LOCALE_HR] = { "hr", false, PHX_TX(
        "Pokretanje", "Spremno", "Umetnite kasetu", "Čitanje kasete",
        "Nanesite uzorak", "Mjerenje", "Gotovo", "Pozitivno", "Negativno",
        "Pogreška", "Nedostaje kontrolna linija", "Slaba baterija",
        "Kaseta je istekla", "Ažuriranje firmvera", "Pričekajte", "Pokreni",
        "Kalibriraj", "Status", "Postavke", "Nije dostupno", "Nema radnje") },
    [PHX_LOCALE_HU] = { "hu", false, PHX_TX(
        "Indítás", "Kész", "Helyezze be a kazettát", "Kazetta olvasása",
        "Minta felvitele", "Mérés", "Kész", "Pozitív", "Negatív", "Hiba",
        "Hiányzik a kontrollvonal", "Alacsony akkumulátor", "Lejárt kazetta",
        "Firmware frissítése", "Kérem várjon", "Indítás", "Kalibrálás",
        "Állapot", "Beállítások", "Nem elérhető", "Nincs művelet") },
    [PHX_LOCALE_RO] = { "ro", false, PHX_TX(
        "Pornire", "Gata", "Introduceți cartușul", "Citire cartuș",
        "Aplicați proba", "Măsurare", "Finalizat", "Pozitiv", "Negativ",
        "Eroare", "Lipsește linia de control", "Baterie descărcată",
        "Cartuș expirat", "Actualizare firmware", "Așteptați", "Start",
        "Calibrare", "Stare", "Setări", "Indisponibil", "Nicio acțiune") },
    [PHX_LOCALE_BG] = { "bg", false, PHX_TX(
        "Стартиране", "Готово", "Поставете касета", "Четене на касета",
        "Нанесете проба", "Измерване", "Готово", "Положителен", "Отрицателен",
        "Грешка", "Липсва контролна линия", "Слаба батерия",
        "Касетата е изтекла", "Актуализиране на firmware", "Моля, изчакайте",
        "Старт", "Калибриране", "Състояние", "Настройки", "Недостъпно",
        "Няма действие") },
    [PHX_LOCALE_EL] = { "el", false, PHX_TX(
        "Εκκίνηση", "Έτοιμο", "Εισαγάγετε κασέτα", "Ανάγνωση κασέτας",
        "Εφαρμόστε δείγμα", "Μέτρηση", "Τέλος", "Θετικό", "Αρνητικό",
        "Σφάλμα", "Λείπει η γραμμή ελέγχου", "Χαμηλή μπαταρία",
        "Η κασέτα έληξε", "Ενημέρωση firmware", "Παρακαλώ περιμένετε",
        "Έναρξη", "Βαθμονόμηση", "Κατάσταση", "Ρυθμίσεις", "Μη διαθέσιμο",
        "Καμία ενέργεια") },
    [PHX_LOCALE_DA] = { "da", false, PHX_TX(
        "Starter", "Klar", "Indsæt kassette", "Læser kassette", "Påfør prøve",
        "Måler", "Færdig", "Positiv", "Negativ", "Fejl",
        "Kontrollinje mangler", "Lavt batteri", "Kassette udløbet",
        "Opdaterer firmware", "Vent venligst", "Start", "Kalibrer", "Status",
        "Indstillinger", "Ikke tilgængelig", "Ingen handling") },
    [PHX_LOCALE_SV] = { "sv", false, PHX_TX(
        "Startar", "Klar", "Sätt i kassett", "Läser kassett", "Applicera prov",
        "Mäter", "Klart", "Positiv", "Negativ", "Fel", "Kontrollinje saknas",
        "Låg batterinivå", "Kassett utgången", "Uppdaterar firmware", "Vänta",
        "Start", "Kalibrera", "Status", "Inställningar", "Ej tillgängligt",
        "Ingen åtgärd") },
    [PHX_LOCALE_FI] = { "fi", false, PHX_TX(
        "Käynnistyy", "Valmis", "Aseta kasetti", "Luetaan kasettia",
        "Lisää näyte", "Mitataan", "Valmis", "Positiivinen", "Negatiivinen",
        "Virhe", "Kontrolliviiva puuttuu", "Akku vähissä", "Kasetti vanhentunut",
        "Päivitetään firmwarea", "Odota", "Aloita", "Kalibroi", "Tila",
        "Asetukset", "Ei käytettävissä", "Ei toimintoa") },
    [PHX_LOCALE_ET] = { "et", false, PHX_TX(
        "Käivitamine", "Valmis", "Sisestage kassett", "Kasseti lugemine",
        "Lisage proov", "Mõõtmine", "Valmis", "Positiivne", "Negatiivne",
        "Viga", "Kontrolljoon puudub", "Aku tühi", "Kassett aegunud",
        "Püsivara värskendamine", "Palun oodake", "Start", "Kalibreeri",
        "Olek", "Seaded", "Pole saadaval", "Toiming puudub") },
    [PHX_LOCALE_LV] = { "lv", false, PHX_TX(
        "Startēšana", "Gatavs", "Ievietojiet kaseti", "Kasetes nolasīšana",
        "Uzklājiet paraugu", "Mērīšana", "Pabeigts", "Pozitīvs", "Negatīvs",
        "Kļūda", "Trūkst kontroles līnijas", "Zems akumulators",
        "Kasetei beidzies termiņš", "Programmaparatūras atjaunināšana",
        "Lūdzu, uzgaidiet", "Sākt", "Kalibrēt", "Statuss", "Iestatījumi",
        "Nav pieejams", "Nav darbības") },
    [PHX_LOCALE_LT] = { "lt", false, PHX_TX(
        "Paleidžiama", "Paruošta", "Įdėkite kasetę", "Skaitoma kasetė",
        "Užlašinkite mėginį", "Matuojama", "Atlikta", "Teigiamas",
        "Neigiamas", "Klaida", "Nėra kontrolinės linijos", "Senka baterija",
        "Kasetės galiojimas baigėsi", "Atnaujinama programinė įranga",
        "Palaukite", "Pradėti", "Kalibruoti", "Būsena", "Nustatymai",
        "Nepasiekiama", "Nėra veiksmo") },
    [PHX_LOCALE_GA] = { "ga", false, PHX_TX(
        "Tosú", "Réidh", "Cuir isteach caiséad", "Caiséad á léamh",
        "Cuir sampla i bhfeidhm", "Tomhas", "Críochnaithe", "Dearfach",
        "Diúltach", "Earráid", "Líne rialaithe ar iarraidh", "Ceallraí íseal",
        "Caiséad as dáta", "Firmware á nuashonrú", "Fan le do thoil",
        "Tosaigh", "Calabraigh", "Stádas", "Socruithe", "Níl ar fáil",
        "Gan gníomh") },
    [PHX_LOCALE_MT] = { "mt", false, PHX_TX(
        "Qed jibda", "Lest", "Daħħal il-kartun", "Qari tal-kartun",
        "Applika kampjun", "Kejl", "Lest", "Pożittiv", "Negattiv", "Żball",
        "Linja ta' kontroll nieqsa", "Batterija baxxa", "Kartun skadut",
        "Aġġornament tal-firmware", "Stenna ftit", "Ibda", "Ikkalibra",
        "Status", "Settings", "Mhux disponibbli", "L-ebda azzjoni") },
    [PHX_LOCALE_NO] = { "no", false, PHX_TX(
        "Starter", "Klar", "Sett inn kassett", "Leser kassett", "Påfør prøve",
        "Måler", "Ferdig", "Positiv", "Negativ", "Feil",
        "Kontrollinje mangler", "Lavt batteri", "Kassett utløpt",
        "Oppdaterer firmware", "Vennligst vent", "Start", "Kalibrer", "Status",
        "Innstillinger", "Ikke tilgjengelig", "Ingen handling") },
    [PHX_LOCALE_IS] = { "is", false, PHX_TX(
        "Ræsir", "Tilbúið", "Settu inn hylki", "Les hylki", "Berðu á sýni",
        "Mæling", "Lokið", "Jákvætt", "Neikvætt", "Villa",
        "Stjórnlína vantar", "Lítil rafhlaða", "Hylki útrunnið",
        "Uppfæri fastbúnað", "Vinsamlegast bíðið", "Byrja", "Kvarða",
        "Staða", "Stillingar", "Ekki tiltækt", "Engin aðgerð") },
    [PHX_LOCALE_UK] = { "uk", false, PHX_TX(
        "Запуск", "Готово", "Вставте касету", "Зчитування касети",
        "Нанесіть зразок", "Вимірювання", "Готово", "Позитивний",
        "Негативний", "Помилка", "Немає контрольної лінії",
        "Низький заряд батареї", "Термін касети минув", "Оновлення firmware",
        "Зачекайте", "Старт", "Калібрувати", "Стан", "Налаштування",
        "Недоступно", "Немає дії") },
    [PHX_LOCALE_RU] = { "ru", false, PHX_TX(
        "Запуск", "Готово", "Вставьте кассету", "Чтение кассеты",
        "Нанесите образец", "Измерение", "Готово", "Положительный",
        "Отрицательный", "Ошибка", "Нет контрольной линии",
        "Низкий заряд батареи", "Срок кассеты истек", "Обновление firmware",
        "Подождите", "Старт", "Калибровать", "Статус", "Настройки",
        "Недоступно", "Нет действия") },
    [PHX_LOCALE_TR] = { "tr", false, PHX_TX(
        "Başlatılıyor", "Hazır", "Kartuşu takın", "Kartuş okunuyor",
        "Numuneyi uygulayın", "Ölçülüyor", "Tamam", "Pozitif", "Negatif",
        "Hata", "Kontrol çizgisi yok", "Düşük pil", "Kartuşun süresi doldu",
        "Firmware güncelleniyor", "Lütfen bekleyin", "Başlat", "Kalibre et",
        "Durum", "Ayarlar", "Kullanılamaz", "İşlem yok") },
    [PHX_LOCALE_SR] = { "sr", false, PHX_TX(
        "Покретање", "Спремно", "Уметните касету", "Читање касете",
        "Нанесите узорак", "Мерење", "Готово", "Позитивно", "Негативно",
        "Грешка", "Недостаје контролна линија", "Слаба батерија",
        "Касета је истекла", "Ажурирање firmware-а", "Сачекајте", "Старт",
        "Калибриши", "Статус", "Подешавања", "Недоступно", "Нема радње") },
    [PHX_LOCALE_SQ] = { "sq", false, PHX_TX(
        "Po niset", "Gati", "Vendosni kasetën", "Leximi i kasetës",
        "Aplikoni mostrën", "Matje", "U krye", "Pozitiv", "Negativ", "Gabim",
        "Mungon linja e kontrollit", "Bateri e ulët", "Kaseta ka skaduar",
        "Përditësim firmware", "Ju lutemi prisni", "Nis", "Kalibro",
        "Statusi", "Cilësimet", "Jo i disponueshëm", "Asnjë veprim") },
    [PHX_LOCALE_MK] = { "mk", false, PHX_TX(
        "Стартување", "Подготвено", "Вметнете касета", "Читање касета",
        "Нанесете примерок", "Мерење", "Готово", "Позитивно", "Негативно",
        "Грешка", "Недостасува контролна линија", "Слаба батерија",
        "Касетата е истечена", "Ажурирање firmware", "Ве молиме почекајте",
        "Старт", "Калибрирај", "Статус", "Поставки", "Недостапно",
        "Нема дејство") },
    [PHX_LOCALE_ZH] = { "zh", false, PHX_TX(
        "正在启动", "就绪", "插入试剂盒", "正在读取试剂盒", "加样", "测量中", "完成",
        "阳性", "阴性", "错误", "缺少质控线", "电量低", "试剂盒已过期",
        "正在更新固件", "请稍候", "开始", "校准", "状态", "设置", "不可用",
        "无操作") },
    [PHX_LOCALE_AR] = { "ar", true, PHX_TX(
        "بدء التشغيل", "جاهز", "أدخل الخرطوشة", "قراءة الخرطوشة",
        "أضف العينة", "جار القياس", "تم", "إيجابي", "سلبي", "خطأ",
        "خط التحكم مفقود", "البطارية منخفضة", "انتهت صلاحية الخرطوشة",
        "تحديث البرنامج الثابت", "يرجى الانتظار", "بدء", "معايرة", "الحالة",
        "الإعدادات", "غير متاح", "لا يوجد إجراء") },
};

static phx_locale_t s_locale = PHX_LOCALE_EN;

static char ascii_lower(char c) {
    return (c >= 'A' && c <= 'Z') ? (char)(c - 'A' + 'a') : c;
}

static bool locale_code_matches(const char *code, const char *locale) {
    if (!code || !locale) return false;
    size_t i = 0;
    while (locale[i]) {
        if (ascii_lower(code[i]) != locale[i]) return false;
        ++i;
    }
    return code[i] == 0 || code[i] == '-' || code[i] == '_';
}

void phx_i18n_set_locale(phx_locale_t locale) {
    if (locale < PHX_LOCALE_COUNT) s_locale = locale;
}

phx_locale_t phx_i18n_get_locale(void) { return s_locale; }

const char *phx_i18n_get(phx_str_id_t id) {
    if (id >= PHX_STR_COUNT) return "";
    const char *s = s_locales[s_locale].text[id];
    if (!s) s = s_locales[PHX_LOCALE_EN].text[id];
    return s ? s : "";
}

const char *phx_i18n_locale_str(phx_locale_t l) {
    if (l < PHX_LOCALE_COUNT && s_locales[l].code) return s_locales[l].code;
    return s_locales[PHX_LOCALE_EN].code;
}

phx_locale_t phx_i18n_locale_from_code(const char *code) {
    if (!code) return PHX_LOCALE_EN;
    for (phx_locale_t l = 0; l < PHX_LOCALE_COUNT; ++l) {
        if (locale_code_matches(code, s_locales[l].code)) return l;
    }
    return PHX_LOCALE_EN;
}

bool phx_i18n_locale_is_rtl(phx_locale_t l) {
    return l < PHX_LOCALE_COUNT && s_locales[l].rtl;
}

const char *phx_i18n_supported_locales_csv(void) {
    return PHX_SUPPORTED_LOCALES_CSV;
}

