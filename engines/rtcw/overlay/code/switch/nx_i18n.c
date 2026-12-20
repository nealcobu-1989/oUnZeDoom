// Copyright 2026 oUnZe contributors
// SPDX-License-Identifier: GPL-3.0-or-later
// nx_i18n.c - see nx_i18n.h. The port's own strings in English, Spanish (Latin America), French, Portuguese (Brazil),
// German, Italian, Russian, Japanese, Chinese (Simplified), Korean and Dutch.
#include <switch.h>
#include <stdlib.h>
#include <string.h>
#include "nx_i18n.h"

typedef struct { const char *t[NXL_COUNT]; } nx_str;

// Order: EN, ES, FR, PT, DE, IT, RU, JA, ZH, KO, NL
static const nx_str s_table[] = {
	{{ "The game stopped. Details are in %s%s",
	   "El juego se detuvo. Los detalles están en %s%s",
	   "Le jeu s'est arrêté. Détails dans %s%s",
	   "O jogo parou. Os detalhes estão em %s%s",
	   "Das Spiel wurde beendet. Details stehen in %s%s",
	   "Il gioco si è interrotto. I dettagli sono in %s%s",
	   "Игра остановилась. Подробности в %s%s",
	   "ゲームが停止しました。詳細は %s%s にあります",
	   "游戏已停止。详细信息见 %s%s",
	   "게임이 중지되었습니다. 자세한 내용은 %s%s에 있습니다",
	   "Het spel is gestopt. Details staan in %s%s" }},
	{{ "Start", "Jugar", "Jouer", "Jogar", "Spielen", "Gioca", "Играть", "プレイ", "开始游戏", "플레이", "Spelen" }},
	{{ "Game", "Juego", "Jeu", "Jogo", "Spiel", "Gioco", "Игра", "ゲーム", "游戏", "게임", "Spel" }},
	{{ "Original campaign", "Campaña original", "Campagne d'origine", "Campanha original", "Originalkampagne",
	   "Campagna originale", "Оригинальная кампания", "オリジナルキャンペーン", "原版战役", "오리지널 캠페인",
	   "Originele campagne" }},
	{{ "Frame rate", "Cuadros por segundo", "Images par seconde", "Quadros por segundo", "Bildrate",
	   "Fotogrammi al secondo", "Частота кадров", "フレームレート", "帧率", "프레임 레이트", "Beeldsnelheid" }},
	{{ "Resolution", "Resolución", "Résolution", "Resolução", "Auflösung", "Risoluzione", "Разрешение", "解像度",
	   "分辨率", "해상도", "Resolutie" }},
	{{ "Gyro aiming", "Apuntar con giroscopio", "Visée gyroscopique", "Mira por giroscópio", "Gyro-Zielen",
	   "Mira con giroscopio", "Прицеливание гироскопом", "ジャイロエイム", "体感瞄准", "자이로 조준",
	   "Richten met gyroscoop" }},
	{{ "Right stick sensitivity", "Sensibilidad del stick derecho", "Sensibilité du stick droit",
	   "Sensibilidade do analógico direito", "Empfindlichkeit rechter Stick", "Sensibilità dello stick destro",
	   "Чувствительность правого стика", "右スティック感度", "右摇杆灵敏度", "오른쪽 스틱 감도",
	   "Gevoeligheid rechterstick" }},
	{{ "Gyro sensitivity", "Sensibilidad del giroscopio", "Sensibilité du gyroscope", "Sensibilidade do giroscópio",
	   "Gyro-Empfindlichkeit", "Sensibilità del giroscopio", "Чувствительность гироскопа", "ジャイロ感度",
	   "体感灵敏度", "자이로 감도", "Gevoeligheid gyroscoop" }},
	{{ "Invert gyro up/down", "Invertir giroscopio arriba/abajo", "Inverser le gyroscope haut/bas",
	   "Inverter giroscópio cima/baixo", "Gyro oben/unten umkehren", "Inverti giroscopio su/giù",
	   "Инвертировать гироскоп по вертикали", "ジャイロの上下を反転", "反转体感上下方向", "자이로 상하 반전",
	   "Gyroscoop omhoog/omlaag omkeren" }},
	{{ "Language", "Idioma", "Langue", "Idioma", "Sprache", "Lingua", "Язык", "言語", "语言", "언어", "Taal" }},
	{{ "Log files", "Registros (logs)", "Journaux", "Registros (logs)", "Protokolle", "Registri (log)", "Журналы",
	   "ログ", "日志", "로그", "Logbestanden" }},
	{{ "Off", "Desactivado", "Désactivé", "Desativado", "Aus", "Disattivato", "Выкл.", "オフ", "关", "끄기", "Uit" }},
	{{ "On", "Activado", "Activé", "Ativado", "Ein", "Attivato", "Вкл.", "オン", "开", "켜기", "Aan" }},
	{{ "Normal", "Normal", "Normal", "Normal", "Normal", "Normale", "Обычные", "標準", "普通", "보통", "Normaal" }},
	{{ "Detailed", "Detallado", "Détaillé", "Detalhado", "Ausführlich", "Dettagliato", "Подробные", "詳細", "详细",
	   "자세히", "Uitgebreid" }},
	{{ "Console language", "Idioma de la consola", "Langue de la console", "Idioma do console",
	   "Sprache der Konsole", "Lingua della console", "Язык консоли", "本体の言語", "主机语言", "본체 언어",
	   "Taal van de console" }},
	{{ "Exit", "Salir", "Quitter", "Sair", "Beenden", "Esci", "Выход", "終了", "退出", "종료", "Afsluiten" }},
	{{ "Game files missing", "Faltan archivos del juego", "Fichiers du jeu manquants", "Arquivos do jogo ausentes",
	   "Spieldateien fehlen", "File del gioco mancanti", "Не хватает файлов игры", "ゲームファイルがありません",
	   "缺少游戏文件", "게임 파일이 없습니다", "Spelbestanden ontbreken" }},
	{{ "Copy pak0.pk3 and sp_pak1.pk3 to sp_pak3.pk3 from the Main folder of your PC game into:",
	   "Copia pak0.pk3 y sp_pak1.pk3 a sp_pak3.pk3 de la carpeta Main del juego de tu PC en:",
	   "Copiez pak0.pk3 et sp_pak1.pk3 à sp_pak3.pk3 depuis le dossier Main du jeu sur PC vers :",
	   "Copie pak0.pk3 e sp_pak1.pk3 a sp_pak3.pk3 da pasta Main do jogo no PC para:",
	   "Kopiere pak0.pk3 und sp_pak1.pk3 bis sp_pak3.pk3 aus dem Ordner Main des PC-Spiels nach:",
	   "Copia pak0.pk3 e i file da sp_pak1.pk3 a sp_pak3.pk3 dalla cartella Main del gioco per PC in:",
	   "Скопируйте pak0.pk3 и файлы с sp_pak1.pk3 по sp_pak3.pk3 из папки Main игры для ПК в:",
	   "PC版ゲームの Main フォルダーから pak0.pk3 と sp_pak1.pk3～sp_pak3.pk3 を次の場所にコピーしてください:",
	   "请将 PC 版游戏 Main 文件夹中的 pak0.pk3 和 sp_pak1.pk3 至 sp_pak3.pk3 复制到：",
	   "PC 게임의 Main 폴더에서 pak0.pk3와 sp_pak1.pk3~sp_pak3.pk3를 다음 위치로 복사하세요:",
	   "Kopieer pak0.pk3 en sp_pak1.pk3 t/m sp_pak3.pk3 uit de map Main van het pc-spel naar:" }},
	{{ "Also add sp_pak4.pk3 from iortcw's patch-data-141.zip (see README.txt).",
	   "Agrega también sp_pak4.pk3 de patch-data-141.zip de iortcw (ver README.txt).",
	   "Ajoutez aussi sp_pak4.pk3 de patch-data-141.zip d'iortcw (voir README.txt).",
	   "Adicione também o sp_pak4.pk3 do patch-data-141.zip do iortcw (veja README.txt).",
	   "Füge auch sp_pak4.pk3 aus iortcws patch-data-141.zip hinzu (siehe README.txt).",
	   "Aggiungi anche sp_pak4.pk3 da patch-data-141.zip di iortcw (vedi README.txt).",
	   "Добавьте также sp_pak4.pk3 из patch-data-141.zip от iortcw (см. README.txt).",
	   "iortcw の patch-data-141.zip にある sp_pak4.pk3 も追加してください（README.txt を参照）。",
	   "另外请加入 iortcw 的 patch-data-141.zip 中的 sp_pak4.pk3（见 README.txt）。",
	   "iortcw의 patch-data-141.zip에 있는 sp_pak4.pk3도 추가하세요(README.txt 참조).",
	   "Voeg ook sp_pak4.pk3 uit patch-data-141.zip van iortcw toe (zie README.txt)." }},
	{{ "40 fps (30 on a 60 Hz screen)", "40 fps (30 en una pantalla de 60 Hz)", "40 fps (30 sur un écran à 60 Hz)",
	   "40 fps (30 em uma tela de 60 Hz)", "40 fps (30 auf einem 60-Hz-Bildschirm)",
	   "40 fps (30 su uno schermo a 60 Hz)", "40 кадр/с (30 на экране 60 Гц)", "40 fps（60 Hz の画面では 30）",
	   "40 fps（60 Hz 屏幕上为 30）", "40fps(60Hz 화면에서는 30)", "40 fps (30 op een 60Hz-scherm)" }},
	{{ "Up/Down: choose   Left/Right: change   A or +: start   B: exit",
	   "Arriba/Abajo: elegir   Izquierda/Derecha: cambiar   A o +: jugar   B: salir",
	   "Haut/Bas : choisir   Gauche/Droite : modifier   A ou + : jouer   B : quitter",
	   "Cima/Baixo: escolher   Esquerda/Direita: mudar   A ou +: jogar   B: sair",
	   "Oben/Unten: wählen   Links/Rechts: ändern   A oder +: spielen   B: beenden",
	   "Su/Giù: scegli   Sinistra/Destra: cambia   A o +: gioca   B: esci",
	   "Вверх/вниз: выбор   Влево/вправо: изменить   A или +: играть   B: выход",
	   "上下: 選択   左右: 変更   A または +: プレイ   B: 終了",
	   "上/下：选择   左/右：更改   A 或 +：开始   B：退出",
	   "위/아래: 선택   왼쪽/오른쪽: 변경   A 또는 +: 플레이   B: 종료",
	   "Omhoog/omlaag: kiezen   Links/rechts: wijzigen   A of +: spelen   B: afsluiten" }},
	{{ "In menus: left stick or touch moves the pointer, A confirms, B goes back. After a load, A starts the mission.",
	   "En los menús: el stick izquierdo o la pantalla táctil mueven el puntero, A confirma, B vuelve. Tras cargar, A empieza la misión.",
	   "Dans les menus : le stick gauche ou l'écran tactile déplacent le pointeur, A valide, B revient. Après un chargement, A lance la mission.",
	   "Nos menus: o analógico esquerdo ou a tela de toque movem o ponteiro, A confirma, B volta. Depois de carregar, A inicia a missão.",
	   "In Menüs: Linker Stick oder Touchscreen bewegt den Zeiger, A bestätigt, B geht zurück. Nach dem Laden startet A die Mission.",
	   "Nei menu: lo stick sinistro o il touchscreen muovono il puntatore, A conferma, B torna indietro. Dopo il caricamento, A avvia la missione.",
	   "В меню: левый стик или сенсорный экран двигают указатель, A — подтвердить, B — назад. После загрузки A начинает миссию.",
	   "メニューでは左スティックまたはタッチでポインターを動かし、A で決定、B で戻る。読み込み後は A でミッションを開始します。",
	   "菜单中：用左摇杆或触摸屏移动指针，A 确认，B 返回。加载完成后按 A 开始任务。",
	   "메뉴에서는 왼쪽 스틱이나 터치로 포인터를 움직이고, A로 확인, B로 뒤로. 로딩 후 A로 임무를 시작합니다.",
	   "In menu's: de linkerstick of het touchscreen beweegt de aanwijzer, A bevestigt, B gaat terug. Na het laden start A de missie." }},
	{{ "Game files found", "Archivos del juego encontrados", "Fichiers du jeu trouvés", "Arquivos do jogo encontrados",
	   "Spieldateien gefunden", "File del gioco trovati", "Файлы игры найдены", "ゲームファイルが見つかりました",
	   "已找到游戏文件", "게임 파일을 찾았습니다", "Spelbestanden gevonden" }},
	{{ "Starting...", "Iniciando...", "Démarrage...", "Iniciando...", "Wird gestartet...", "Avvio...", "Запуск...",
	   "起動中...", "正在启动...", "시작하는 중...", "Bezig met starten..." }},
};

static const char *const s_names[NXL_COUNT] = {
	"English", "Español", "Français", "Português (Brasil)", "Deutsch", "Italiano", "Русский", "日本語", "简体中文",
	"한국어", "Nederlands",
};
static const char *const s_codes[NXL_COUNT] = { "en", "es", "fr", "pt", "de", "it", "ru", "ja", "zh", "ko", "nl" };

static int s_choice = NXL_AUTO;
static int s_lang = NXL_EN;
static int s_console = -2;

int nxi18n_console(void)
{
	if (s_console != -2) return s_console;
	s_console = NXL_EN;
	u64 code = 0;
	SetLanguage lang;
	if (R_SUCCEEDED(setInitialize()))
	{
		if (R_SUCCEEDED(setGetSystemLanguage(&code)) && R_SUCCEEDED(setMakeLanguage(code, &lang)))
		{
			switch (lang)
			{
			case SetLanguage_ES: case SetLanguage_ES419: s_console = NXL_ES; break;
			case SetLanguage_FR: case SetLanguage_FRCA: s_console = NXL_FR; break;
			case SetLanguage_PT: case SetLanguage_PTBR: s_console = NXL_PT; break;
			case SetLanguage_DE: s_console = NXL_DE; break;
			case SetLanguage_IT: s_console = NXL_IT; break;
			case SetLanguage_RU: s_console = NXL_RU; break;
			case SetLanguage_JA: s_console = NXL_JA; break;
			case SetLanguage_ZHCN: case SetLanguage_ZHHANS: case SetLanguage_ZHTW: case SetLanguage_ZHHANT:
				s_console = NXL_ZH; break;
			case SetLanguage_KO: s_console = NXL_KO; break;
			case SetLanguage_NL: s_console = NXL_NL; break;
			default: s_console = NXL_EN; break;
			}
		}
		setExit();
	}
	return s_console;
}

void nxi18n_set(int choice)
{
	if (choice < NXL_AUTO || choice >= NXL_COUNT) choice = NXL_AUTO;
	s_choice = choice;
	s_lang = choice == NXL_AUTO ? nxi18n_console() : choice;
}

int nxi18n_choice(void) { return s_choice; }
int nxi18n_lang(void) { return s_lang; }
const char *nxi18n_name(int lang) { return lang >= 0 && lang < NXL_COUNT ? s_names[lang] : "?"; }
const char *nxi18n_code(int choice) { return choice >= 0 && choice < NXL_COUNT ? s_codes[choice] : "auto"; }

int nxi18n_from_code(const char *code)
{
	for (int i = 0; i < NXL_COUNT; i++)
		if (!strcmp(code, s_codes[i])) return i;
	return NXL_AUTO;
}

const char *nxi18n_tr(const char *en)
{
	for (size_t i = 0; i < sizeof s_table / sizeof s_table[0]; i++)
		if (!strcmp(s_table[i].t[0], en))
			return s_table[i].t[s_lang] ? s_table[i].t[s_lang] : en;
	return en;
}
