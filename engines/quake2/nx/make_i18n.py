# Writes nx_i18n_strings.inc for the Quake II launcher. Columns: en, es-419, fr, pt-BR, de, it, ru, ja, zh-Hans, ko, nl.
import json, sys
S = []
def t(*cols):
    assert len(cols) == 11, cols[0]
    S.append(cols)

t("F O R   S W I T C H   2", "P A R A   S W I T C H   2", "P O U R   S W I T C H   2", "P A R A   S W I T C H   2", "F Ü R   S W I T C H   2", "P E R   S W I T C H   2", "Д Л Я   S W I T C H   2", "S W I T C H   2   版", "S W I T C H   2   版", "S W I T C H   2   용", "V O O R   S W I T C H   2")
t("PLAY", "JUGAR", "JOUER", "JOGAR", "SPIELEN", "GIOCA", "ИГРАТЬ", "プレイ", "开始", "플레이", "SPELEN")
t("MODS", "MODS", "MODS", "MODS", "MODS", "MOD", "МОДЫ", "MOD", "模组", "모드", "MODS")
t("OPTIONS", "OPCIONES", "OPTIONS", "OPÇÕES", "OPTIONEN", "OPZIONI", "НАСТРОЙКИ", "オプション", "选项", "옵션", "OPTIES")
t("OPEN", "ABRIR", "OUVRIR", "ABRIR", "ÖFFNEN", "APRI", "ОТКРЫТЬ", "開く", "打开", "열기", "OPENEN")
t("DOCKED", "EN TV", "SUR TV", "NA TV", "AM TV", "SU TV", "НА ТВ", "TVモード", "电视模式", "TV 모드", "OP TV")
t("HANDHELD", "PORTÁTIL", "PORTABLE", "PORTÁTIL", "HANDHELD", "PORTATILE", "ПОРТАТИВНЫЙ", "携帯モード", "掌机模式", "휴대 모드", "HANDHELD")
t("ENHANCED", "MEJORADA", "AMÉLIORÉE", "APRIMORADA", "ERWEITERT", "MIGLIORATA", "УЛУЧШЕННАЯ", "強化版", "增强版", "향상판", "VERBETERD")
t("ORIGINAL", "ORIGINAL", "ORIGINALE", "ORIGINAL", "ORIGINAL", "ORIGINALE", "ОРИГИНАЛ", "オリジナル版", "原版", "오리지널", "ORIGINEEL")
for name in ("Quake II", "Quake II 64", "Call of the Machine", "The Reckoning", "Ground Zero"):
    t(*([name] * 11))
t("Enhanced edition (2023)", "Edición mejorada (2023)", "Édition améliorée (2023)", "Edição aprimorada (2023)", "Erweiterte Ausgabe (2023)", "Edizione migliorata (2023)", "Улучшенное издание (2023)", "強化版（2023年）", "增强版（2023年）", "향상판 (2023)", "Verbeterde editie (2023)")
t("Original edition (1997)", "Edición original (1997)", "Édition originale (1997)", "Edição original (1997)", "Originalausgabe (1997)", "Edizione originale (1997)", "Оригинальное издание (1997)", "オリジナル版（1997年）", "原版（1997年）", "오리지널판 (1997)", "Originele editie (1997)")
t("Original edition: mission pack 1", "Edición original: pack de misiones 1", "Édition originale : extension 1", "Edição original: pacote de missões 1", "Originalausgabe: Missionspaket 1", "Edizione originale: espansione 1", "Оригинальное издание: дополнение 1", "オリジナル版：ミッションパック1", "原版：任务包 1", "오리지널판: 미션 팩 1", "Originele editie: missiepakket 1")
t("Original edition: mission pack 2", "Edición original: pack de misiones 2", "Édition originale : extension 2", "Edição original: pacote de missões 2", "Originalausgabe: Missionspaket 2", "Edizione originale: espansione 2", "Оригинальное издание: дополнение 2", "オリジナル版：ミッションパック2", "原版：任务包 2", "오리지널판: 미션 팩 2", "Originele editie: missiepakket 2")
t("Game menu", "Menú del juego", "Menu du jeu", "Menu do jogo", "Spielmenü", "Menu del gioco", "Меню игры", "ゲームメニュー", "游戏菜单", "게임 메뉴", "Spelmenu")
t("Enhanced edition: load a save, settings, multiplayer", "Edición mejorada: cargar partida, ajustes, multijugador", "Édition améliorée : charger une partie, réglages, multijoueur", "Edição aprimorada: carregar jogo, configurações, multijogador", "Erweiterte Ausgabe: Spielstand laden, Einstellungen, Mehrspieler", "Edizione migliorata: carica partita, impostazioni, multigiocatore", "Улучшенное издание: загрузка, настройки, мультиплеер", "強化版：ロード、設定、マルチプレイ", "增强版：读取存档、设置、多人游戏", "향상판: 불러오기, 설정, 멀티플레이", "Verbeterde editie: spel laden, instellingen, multiplayer")
t("Original edition: load a save, settings, multiplayer", "Edición original: cargar partida, ajustes, multijugador", "Édition originale : charger une partie, réglages, multijoueur", "Edição original: carregar jogo, configurações, multijogador", "Originalausgabe: Spielstand laden, Einstellungen, Mehrspieler", "Edizione originale: carica partita, impostazioni, multigiocatore", "Оригинальное издание: загрузка, настройки, мультиплеер", "オリジナル版：ロード、設定、マルチプレイ", "原版：读取存档、设置、多人游戏", "오리지널판: 불러오기, 설정, 멀티플레이", "Originele editie: spel laden, instellingen, multiplayer")
t("Mod for the enhanced edition", "Mod para la edición mejorada", "Mod pour l'édition améliorée", "Mod para a edição aprimorada", "Mod für die erweiterte Ausgabe", "Mod per l'edizione migliorata", "Мод для улучшенного издания", "強化版用MOD", "增强版模组", "향상판용 모드", "Mod voor de verbeterde editie")
t("Mod for the original edition", "Mod para la edición original", "Mod pour l'édition originale", "Mod para a edição original", "Mod für die Originalausgabe", "Mod per l'edizione originale", "Мод для оригинального издания", "オリジナル版用MOD", "原版模组", "오리지널판용 모드", "Mod voor de originele editie")
t("Missing: {0}", "Falta: {0}", "Manquant : {0}", "Faltando: {0}", "Fehlt: {0}", "Manca: {0}", "Не хватает: {0}", "不足：{0}", "缺少：{0}", "없음: {0}", "Ontbreekt: {0}")
t("No game data found", "No se encontraron datos del juego", "Aucune donnée de jeu trouvée", "Nenhum dado do jogo encontrado", "Keine Spieldaten gefunden", "Nessun dato di gioco trovato", "Данные игры не найдены", "ゲームデータが見つかりません", "未找到游戏数据", "게임 데이터를 찾을 수 없습니다", "Geen speldata gevonden")
t("Copy the files of your own copy of Quake II (Steam or GOG) to the SD card:",
  "Copia a la tarjeta SD los archivos de tu propia copia de Quake II (Steam o GOG):",
  "Copiez sur la carte SD les fichiers de votre propre exemplaire de Quake II (Steam ou GOG) :",
  "Copie para o cartão SD os arquivos da sua própria cópia de Quake II (Steam ou GOG):",
  "Kopiere die Dateien deiner eigenen Quake-II-Kopie (Steam oder GOG) auf die SD-Karte:",
  "Copia sulla scheda SD i file della tua copia di Quake II (Steam o GOG):",
  "Скопируйте на SD-карту файлы своей копии Quake II (Steam или GOG):",
  "お持ちのQuake II（SteamまたはGOG）のファイルをSDカードにコピーしてください：",
  "请将你自己的 Quake II（Steam 或 GOG）的文件复制到 SD 卡：",
  "갖고 있는 Quake II(Steam 또는 GOG)의 파일을 SD 카드에 복사하세요:",
  "Kopieer de bestanden van je eigen Quake II (Steam of GOG) naar de SD-kaart:")
t('Enhanced edition: the contents of \\"Quake 2/rerelease\\" go to switch/quake2/rerelease/ (Q2Game.kpf and the baseq2 folder).',
  'Edición mejorada: el contenido de \\"Quake 2/rerelease\\" va en switch/quake2/rerelease/ (Q2Game.kpf y la carpeta baseq2).',
  'Édition améliorée : le contenu de \\"Quake 2/rerelease\\" va dans switch/quake2/rerelease/ (Q2Game.kpf et le dossier baseq2).',
  'Edição aprimorada: o conteúdo de \\"Quake 2/rerelease\\" vai em switch/quake2/rerelease/ (Q2Game.kpf e a pasta baseq2).',
  'Erweiterte Ausgabe: Der Inhalt von \\"Quake 2/rerelease\\" kommt nach switch/quake2/rerelease/ (Q2Game.kpf und der Ordner baseq2).',
  'Edizione migliorata: il contenuto di \\"Quake 2/rerelease\\" va in switch/quake2/rerelease/ (Q2Game.kpf e la cartella baseq2).',
  'Улучшенное издание: содержимое \\"Quake 2/rerelease\\" — в switch/quake2/rerelease/ (Q2Game.kpf и папка baseq2).',
  '強化版：\\"Quake 2/rerelease\\" の中身を switch/quake2/rerelease/ へ（Q2Game.kpf と baseq2 フォルダ）。',
  '增强版：将 \\"Quake 2/rerelease\\" 的内容放到 switch/quake2/rerelease/（Q2Game.kpf 和 baseq2 文件夹）。',
  '향상판: \\"Quake 2/rerelease\\"의 내용을 switch/quake2/rerelease/에 넣으세요(Q2Game.kpf와 baseq2 폴더).',
  'Verbeterde editie: de inhoud van \\"Quake 2/rerelease\\" gaat naar switch/quake2/rerelease/ (Q2Game.kpf en de map baseq2).')
t('Original edition: \\"Quake 2/baseq2\\", \\"xatrix\\" and \\"rogue\\" go to switch/quake2/classic/.',
  'Edición original: \\"Quake 2/baseq2\\", \\"xatrix\\" y \\"rogue\\" van en switch/quake2/classic/.',
  'Édition originale : \\"Quake 2/baseq2\\", \\"xatrix\\" et \\"rogue\\" vont dans switch/quake2/classic/.',
  'Edição original: \\"Quake 2/baseq2\\", \\"xatrix\\" e \\"rogue\\" vão em switch/quake2/classic/.',
  'Originalausgabe: \\"Quake 2/baseq2\\", \\"xatrix\\" und \\"rogue\\" kommen nach switch/quake2/classic/.',
  'Edizione originale: \\"Quake 2/baseq2\\", \\"xatrix\\" e \\"rogue\\" vanno in switch/quake2/classic/.',
  'Оригинальное издание: \\"Quake 2/baseq2\\", \\"xatrix\\" и \\"rogue\\" — в switch/quake2/classic/.',
  'オリジナル版：\\"Quake 2/baseq2\\"、\\"xatrix\\"、\\"rogue\\" を switch/quake2/classic/ へ。',
  '原版：将 \\"Quake 2/baseq2\\"、\\"xatrix\\" 和 \\"rogue\\" 放到 switch/quake2/classic/。',
  '오리지널판: \\"Quake 2/baseq2\\", \\"xatrix\\", \\"rogue\\"를 switch/quake2/classic/에 넣으세요.',
  'Originele editie: \\"Quake 2/baseq2\\", \\"xatrix\\" en \\"rogue\\" gaan naar switch/quake2/classic/.')
t("README-SD.txt in switch/quake2 has the details.", "README-SD.txt en switch/quake2 tiene los detalles.", "README-SD.txt dans switch/quake2 donne les détails.", "README-SD.txt em switch/quake2 tem os detalhes.", "Details stehen in README-SD.txt in switch/quake2.", "I dettagli sono in README-SD.txt in switch/quake2.", "Подробности — в README-SD.txt в switch/quake2.", "詳しくは switch/quake2 の README-SD.txt をご覧ください。", "详情见 switch/quake2 中的 README-SD.txt。", "자세한 내용은 switch/quake2의 README-SD.txt에 있습니다.", "README-SD.txt in switch/quake2 geeft de details.")
t("Opens the game's own menu: load a saved game, change the controls and video settings, or start a multiplayer game.",
  "Abre el menú propio del juego: carga una partida, cambia los controles y el video, o inicia una partida multijugador.",
  "Ouvre le menu du jeu : charger une partie, changer les commandes et la vidéo, ou lancer une partie multijoueur.",
  "Abre o menu do próprio jogo: carregue um jogo salvo, mude os controles e o vídeo, ou comece uma partida multijogador.",
  "Öffnet das Menü des Spiels: Spielstand laden, Steuerung und Grafik ändern oder ein Mehrspielerspiel starten.",
  "Apre il menu del gioco: carica una partita, cambia comandi e video, o avvia una partita multigiocatore.",
  "Открывает меню самой игры: загрузка сохранения, управление и графика, сетевая игра.",
  "ゲーム本来のメニューを開きます：セーブデータのロード、操作や映像の設定、マルチプレイ。",
  "打开游戏自己的菜单：读取存档、更改操作和画面设置，或开始多人游戏。",
  "게임 자체 메뉴를 엽니다: 저장한 게임 불러오기, 조작과 화면 설정, 멀티플레이.",
  "Opent het eigen menu van het spel: een opgeslagen spel laden, besturing en beeld instellen, of multiplayer starten.")
t("Starts a new game at {0}.", "Empieza una partida nueva en {0}.", "Commence une nouvelle partie sur {0}.", "Começa um novo jogo em {0}.", "Startet ein neues Spiel auf {0}.", "Inizia una nuova partita da {0}.", "Начинает новую игру на {0}.", "{0} から新しいゲームを始めます。", "从 {0} 开始新游戏。", "{0}에서 새 게임을 시작합니다.", "Begint een nieuw spel op {0}.")
t("Skill: {0}", "Dificultad: {0}", "Difficulté : {0}", "Dificuldade: {0}", "Schwierigkeit: {0}", "Difficoltà: {0}", "Сложность: {0}", "難易度：{0}", "难度：{0}", "난이도: {0}", "Moeilijkheid: {0}")
t("The re-release's game code (q2pro-rerelease-dll) plays every unit of the enhanced edition.",
  "El código de juego de la reedición (q2pro-rerelease-dll) juega todas las unidades de la edición mejorada.",
  "Le code de jeu de la réédition (q2pro-rerelease-dll) fait tourner toutes les unités de l'édition améliorée.",
  "O código de jogo do relançamento (q2pro-rerelease-dll) roda todas as unidades da edição aprimorada.",
  "Der Spielcode der Neuauflage (q2pro-rerelease-dll) spielt alle Einheiten der erweiterten Ausgabe.",
  "Il codice di gioco della riedizione (q2pro-rerelease-dll) fa girare tutte le unità dell'edizione migliorata.",
  "Игровой код переиздания (q2pro-rerelease-dll) запускает все части улучшенного издания.",
  "リマスター版のゲームコード（q2pro-rerelease-dll）で強化版の全ユニットを遊べます。",
  "重制版的游戏代码（q2pro-rerelease-dll）可运行增强版的所有单元。",
  "리마스터의 게임 코드(q2pro-rerelease-dll)로 향상판의 모든 유닛을 플레이합니다.",
  "De spelcode van de heruitgave (q2pro-rerelease-dll) speelt elke unit van de verbeterde editie.")
t("The original game code. Saved games of the two editions are kept apart.",
  "El código de juego original. Las partidas guardadas de las dos ediciones van por separado.",
  "Le code de jeu d'origine. Les sauvegardes des deux éditions restent séparées.",
  "O código de jogo original. Os jogos salvos das duas edições ficam separados.",
  "Der ursprüngliche Spielcode. Die Spielstände der beiden Ausgaben bleiben getrennt.",
  "Il codice di gioco originale. I salvataggi delle due edizioni restano separati.",
  "Оригинальный игровой код. Сохранения двух изданий хранятся отдельно.",
  "オリジナルのゲームコードです。2つの版のセーブデータは別々に保存されます。",
  "原版游戏代码。两个版本的存档分开保存。",
  "오리지널 게임 코드입니다. 두 판의 저장 데이터는 따로 보관됩니다.",
  "De originele spelcode. Opgeslagen spellen van de twee edities blijven gescheiden.")
t("No mods yet", "Todavía no hay mods", "Pas encore de mods", "Ainda não há mods", "Noch keine Mods", "Ancora nessuna mod", "Модов пока нет", "MODはまだありません", "还没有模组", "아직 모드가 없습니다", "Nog geen mods")
t("A mod is a folder with .pak or .pkz files or a maps folder. Put mods for the enhanced edition in switch/quake2/rerelease/ and mods for the original edition in switch/quake2/classic/, next to baseq2. Mods that need their own game code (a .dll or .so) cannot run on this console.",
  "Un mod es una carpeta con archivos .pak o .pkz o una carpeta maps. Pon los mods de la edición mejorada en switch/quake2/rerelease/ y los de la edición original en switch/quake2/classic/, junto a baseq2. Los mods que traen su propio código de juego (un .dll o .so) no pueden funcionar en esta consola.",
  "Un mod est un dossier avec des fichiers .pak ou .pkz ou un dossier maps. Placez les mods de l'édition améliorée dans switch/quake2/rerelease/ et ceux de l'édition originale dans switch/quake2/classic/, à côté de baseq2. Les mods qui ont leur propre code de jeu (un .dll ou .so) ne peuvent pas tourner sur cette console.",
  "Um mod é uma pasta com arquivos .pak ou .pkz ou uma pasta maps. Coloque os mods da edição aprimorada em switch/quake2/rerelease/ e os da edição original em switch/quake2/classic/, ao lado de baseq2. Mods que precisam de código de jogo próprio (um .dll ou .so) não rodam neste console.",
  "Ein Mod ist ein Ordner mit .pak- oder .pkz-Dateien oder einem Ordner maps. Mods für die erweiterte Ausgabe kommen nach switch/quake2/rerelease/, Mods für die Originalausgabe nach switch/quake2/classic/, neben baseq2. Mods mit eigenem Spielcode (eine .dll oder .so) laufen auf dieser Konsole nicht.",
  "Una mod è una cartella con file .pak o .pkz o una cartella maps. Metti le mod dell'edizione migliorata in switch/quake2/rerelease/ e quelle dell'edizione originale in switch/quake2/classic/, accanto a baseq2. Le mod che richiedono un proprio codice di gioco (un .dll o .so) non possono girare su questa console.",
  "Мод — это папка с файлами .pak или .pkz или с папкой maps. Моды для улучшенного издания кладите в switch/quake2/rerelease/, для оригинального — в switch/quake2/classic/, рядом с baseq2. Моды со своим игровым кодом (.dll или .so) на этой консоли не работают.",
  "MODとは、.pak や .pkz ファイル、または maps フォルダを含むフォルダです。強化版のMODは switch/quake2/rerelease/ に、オリジナル版のMODは switch/quake2/classic/ に、baseq2 と並べて置いてください。独自のゲームコード（.dll や .so）が必要なMODはこの本体では動きません。",
  "模组是一个包含 .pak 或 .pkz 文件或 maps 文件夹的文件夹。增强版的模组放在 switch/quake2/rerelease/，原版的模组放在 switch/quake2/classic/，与 baseq2 并列。需要自带游戏代码（.dll 或 .so）的模组无法在本主机上运行。",
  "모드는 .pak 또는 .pkz 파일이나 maps 폴더가 든 폴더입니다. 향상판 모드는 switch/quake2/rerelease/에, 오리지널판 모드는 switch/quake2/classic/에 baseq2 옆에 넣으세요. 자체 게임 코드(.dll 또는 .so)가 필요한 모드는 이 기기에서 실행할 수 없습니다.",
  "Een mod is een map met .pak- of .pkz-bestanden of een map maps. Zet mods voor de verbeterde editie in switch/quake2/rerelease/ en mods voor de originele editie in switch/quake2/classic/, naast baseq2. Mods met eigen spelcode (een .dll of .so) werken niet op deze console.")
t("{0} map|{0} maps", "{0} mapa|{0} mapas", "{0} carte|{0} cartes", "{0} mapa|{0} mapas", "{0} Karte|{0} Karten", "{0} mappa|{0} mappe", "{0} карта|{0} карты|{0} карт", "{0}マップ", "{0} 张地图", "맵 {0}개", "{0} map|{0} maps")
t("No maps found in this mod: it opens with the game's menu.", "No se encontraron mapas en este mod: se abre con el menú del juego.", "Aucune carte trouvée dans ce mod : il s'ouvre sur le menu du jeu.", "Nenhum mapa encontrado neste mod: ele abre no menu do jogo.", "Keine Karten in diesem Mod gefunden: Er startet mit dem Spielmenü.", "Nessuna mappa trovata in questa mod: si apre con il menu del gioco.", "В этом моде нет карт: он откроется в меню игры.", "このMODにはマップがありません。ゲームメニューで開きます。", "此模组中没有找到地图：将以游戏菜单打开。", "이 모드에서 맵을 찾지 못했습니다. 게임 메뉴로 엽니다.", "Geen maps gevonden in deze mod: hij opent met het spelmenu.")
t("MAPS: PRESS RIGHT TO PICK ONE", "MAPAS: PULSA DERECHA PARA ELEGIR UNO", "CARTES : DROITE POUR EN CHOISIR UNE", "MAPAS: APERTE DIREITA PARA ESCOLHER", "KARTEN: RECHTS ZUM AUSWÄHLEN", "MAPPE: DESTRA PER SCEGLIERNE UNA", "КАРТЫ: ВПРАВО, ЧТОБЫ ВЫБРАТЬ", "マップ：右で選択", "地图：按右键选择", "맵: 오른쪽으로 선택", "MAPS: RECHTS OM ER EEN TE KIEZEN")
t("MAPS", "MAPAS", "CARTES", "MAPAS", "KARTEN", "MAPPE", "КАРТЫ", "マップ", "地图", "맵", "MAPS")
t("Auto ({0})", "Automático ({0})", "Auto ({0})", "Automático ({0})", "Automatisch ({0})", "Automatico ({0})", "Авто ({0})", "自動（{0}）", "自动（{0}）", "자동 ({0})", "Automatisch ({0})")
t("Language", "Idioma", "Langue", "Idioma", "Sprache", "Lingua", "Язык", "言語", "语言", "언어", "Taal")
t("The language of this launcher. The game itself is in English: Quake II's fonts have no other letters.",
  "El idioma de este lanzador. El juego en sí está en inglés: las fuentes de Quake II no tienen otras letras.",
  "La langue de ce lanceur. Le jeu lui-même est en anglais : les polices de Quake II n'ont pas d'autres lettres.",
  "O idioma deste iniciador. O jogo em si fica em inglês: as fontes de Quake II não têm outras letras.",
  "Die Sprache dieses Launchers. Das Spiel selbst ist auf Englisch: Die Schriften von Quake II haben keine anderen Buchstaben.",
  "La lingua di questo launcher. Il gioco è in inglese: i caratteri di Quake II non hanno altre lettere.",
  "Язык этого лаунчера. Сама игра на английском: в шрифтах Quake II нет других букв.",
  "このランチャーの言語です。ゲーム本体は英語です（Quake II のフォントには他の文字がありません）。",
  "本启动器的语言。游戏本身为英文：Quake II 的字体没有其他文字。",
  "이 런처의 언어입니다. 게임 자체는 영어입니다. Quake II 글꼴에는 다른 글자가 없습니다.",
  "De taal van deze launcher. Het spel zelf is in het Engels: de lettertypen van Quake II hebben geen andere letters.")
t("Frame rate", "Cuadros por segundo", "Fréquence d'images", "Taxa de quadros", "Bildrate", "Frame rate", "Частота кадров", "フレームレート", "帧率", "프레임 레이트", "Framerate")
t("120 fps uses the console screen's 120 Hz with VRR. 40/30 saves battery.",
  "120 fps usa los 120 Hz de la pantalla de la consola con VRR. 40/30 ahorra batería.",
  "120 fps utilise les 120 Hz de l'écran de la console avec VRR. 40/30 économise la batterie.",
  "120 fps usa os 120 Hz da tela do console com VRR. 40/30 economiza bateria.",
  "120 fps nutzt die 120 Hz des Konsolenbildschirms mit VRR. 40/30 spart Akku.",
  "120 fps usa i 120 Hz dello schermo della console con VRR. 40/30 risparmia batteria.",
  "120 fps использует 120 Гц экрана консоли с VRR. 40/30 экономит батарею.",
  "120 fps は本体画面の 120 Hz と VRR を使います。40/30 はバッテリーを節約します。",
  "120 fps 使用主机屏幕的 120 Hz 与 VRR。40/30 更省电。",
  "120 fps는 본체 화면의 120 Hz와 VRR을 씁니다. 40/30은 배터리를 아낍니다.",
  "120 fps gebruikt de 120 Hz van het consolescherm met VRR. 40/30 spaart de batterij.")
t("Resolution", "Resolución", "Résolution", "Resolução", "Auflösung", "Risoluzione", "Разрешение", "解像度", "分辨率", "해상도", "Resolutie")
t("The size of the image the game draws; the console scales it to the screen. Lower sizes leave more time for heavy maps and mods.",
  "El tamaño de la imagen que dibuja el juego; la consola la escala a la pantalla. Los tamaños menores dejan más tiempo para mapas y mods pesados.",
  "La taille de l'image dessinée par le jeu ; la console l'adapte à l'écran. Les petites tailles laissent plus de temps aux cartes et mods lourds.",
  "O tamanho da imagem que o jogo desenha; o console a ajusta à tela. Tamanhos menores deixam mais tempo para mapas e mods pesados.",
  "Die Größe des Bildes, das das Spiel zeichnet; die Konsole skaliert es auf den Bildschirm. Kleinere Größen lassen mehr Zeit für aufwendige Karten und Mods.",
  "La dimensione dell'immagine che il gioco disegna; la console la scala sullo schermo. Dimensioni minori lasciano più tempo a mappe e mod pesanti.",
  "Размер изображения, которое рисует игра; консоль масштабирует его под экран. Меньшие размеры оставляют больше времени тяжёлым картам и модам.",
  "ゲームが描く画像のサイズです。本体が画面に合わせて拡大します。小さいほど重いマップやMODに余裕ができます。",
  "游戏绘制的画面大小，主机会缩放到屏幕。尺寸越小，越能应付复杂的地图和模组。",
  "게임이 그리는 화면 크기입니다. 본체가 화면에 맞게 늘립니다. 작을수록 무거운 맵과 모드에 여유가 생깁니다.",
  "De grootte van het beeld dat het spel tekent; de console schaalt het naar het scherm. Kleinere formaten laten meer tijd voor zware maps en mods.")
t("Gyro aiming", "Apuntado con giroscopio", "Visée gyroscopique", "Mira por giroscópio", "Gyro-Zielen", "Mira giroscopica", "Прицеливание гироскопом", "ジャイロ照準", "体感瞄准", "자이로 조준", "Richten met gyro")
t("Turn the console or the right Joy-Con to aim. While ZL is held: the gyro only works while you hold ZL.",
  "Gira la consola o el Joy-Con derecho para apuntar. Mientras se pulsa ZL: el giroscopio solo funciona mientras mantienes ZL.",
  "Tournez la console ou le Joy-Con droit pour viser. Avec ZL maintenu : le gyroscope ne marche que si vous tenez ZL.",
  "Gire o console ou o Joy-Con direito para mirar. Com ZL pressionado: o giroscópio só funciona enquanto você segura ZL.",
  "Drehe die Konsole oder den rechten Joy-Con zum Zielen. Mit gehaltenem ZL: Das Gyro wirkt nur, solange du ZL hältst.",
  "Ruota la console o il Joy-Con destro per mirare. Con ZL premuto: il giroscopio funziona solo mentre tieni premuto ZL.",
  "Поворачивайте консоль или правый Joy-Con, чтобы целиться. При зажатой ZL: гироскоп работает, только пока держите ZL.",
  "本体か右Joy-Conを傾けて狙います。ZLを押している間：ZLを押している間だけジャイロが効きます。",
  "转动主机或右 Joy-Con 来瞄准。按住 ZL 时：只有按住 ZL 时体感才生效。",
  "본체나 오른쪽 Joy-Con을 돌려 조준합니다. ZL을 누르는 동안: ZL을 누르고 있을 때만 자이로가 작동합니다.",
  "Draai de console of de rechter Joy-Con om te richten. Terwijl ZL is ingedrukt: de gyro werkt alleen zolang je ZL vasthoudt.")
t("Gyro sensitivity", "Sensibilidad del giroscopio", "Sensibilité du gyroscope", "Sensibilidade do giroscópio", "Gyro-Empfindlichkeit", "Sensibilità del giroscopio", "Чувствительность гироскопа", "ジャイロ感度", "体感灵敏度", "자이로 감도", "Gyrogevoeligheid")
t("How far the view turns for each degree the controller turns.", "Cuánto gira la vista por cada grado que gira el control.", "De combien la vue tourne pour chaque degré de rotation de la manette.", "Quanto a visão gira para cada grau que o controle gira.", "Wie weit sich die Sicht pro Grad Drehung des Controllers dreht.", "Quanto ruota la visuale per ogni grado di rotazione del controller.", "Насколько поворачивается обзор на каждый градус поворота контроллера.", "コントローラーを1度回したときに視点が回る量です。", "手柄每转动一度，视角转动的幅度。", "컨트롤러를 1도 돌릴 때 시점이 도는 정도입니다.", "Hoe ver het beeld draait per graad die de controller draait.")
t("Right stick speed", "Velocidad del stick derecho", "Vitesse du stick droit", "Velocidade do direcional direito", "Tempo des rechten Sticks", "Velocità dello stick destro", "Скорость правого стика", "右スティックの速さ", "右摇杆速度", "오른쪽 스틱 속도", "Snelheid rechterstick")
t("How fast the right stick turns the view.", "Qué tan rápido gira la vista el stick derecho.", "La vitesse à laquelle le stick droit tourne la vue.", "A velocidade com que o direcional direito gira a visão.", "Wie schnell der rechte Stick die Sicht dreht.", "Quanto velocemente lo stick destro ruota la visuale.", "Как быстро правый стик поворачивает обзор.", "右スティックで視点が回る速さです。", "右摇杆转动视角的速度。", "오른쪽 스틱으로 시점이 도는 속도입니다.", "Hoe snel de rechterstick het beeld draait.")
t("Invert vertical look", "Invertir eje vertical", "Inverser la vue verticale", "Inverter eixo vertical", "Vertikale Sicht umkehren", "Inverti visuale verticale", "Инвертировать вертикальный обзор", "上下の視点を反転", "反转垂直视角", "상하 시점 반전", "Verticaal kijken omkeren")
t("Pushing up looks down, for the right stick and the gyro.", "Empujar hacia arriba mira hacia abajo, con el stick derecho y el giroscopio.", "Pousser vers le haut fait regarder vers le bas, pour le stick droit et le gyroscope.", "Empurrar para cima olha para baixo, no direcional direito e no giroscópio.", "Nach oben drücken schaut nach unten, für den rechten Stick und das Gyro.", "Spingere in alto fa guardare in basso, per lo stick destro e il giroscopio.", "Вверх — взгляд вниз, для правого стика и гироскопа.", "上に倒すと下を向きます（右スティックとジャイロ）。", "向上推则向下看（右摇杆和体感）。", "위로 밀면 아래를 봅니다(오른쪽 스틱과 자이로).", "Omhoog duwen kijkt omlaag, voor de rechterstick en de gyro.")
t("Confirm button", "Botón de confirmar", "Bouton de validation", "Botão de confirmar", "Bestätigungstaste", "Pulsante di conferma", "Кнопка подтверждения", "決定ボタン", "确认键", "확인 버튼", "Bevestigingsknop")
t("Which button confirms in the menus (the other goes back).", "Qué botón confirma en los menús (el otro vuelve atrás).", "Le bouton qui valide dans les menus (l'autre revient en arrière).", "Qual botão confirma nos menus (o outro volta).", "Welche Taste in den Menüs bestätigt (die andere geht zurück).", "Quale pulsante conferma nei menu (l'altro torna indietro).", "Какая кнопка подтверждает в меню (другая — назад).", "メニューで決定するボタンです（もう一方は戻る）。", "菜单中用于确认的按键（另一个为返回）。", "메뉴에서 확인할 버튼입니다(다른 하나는 뒤로).", "Welke knop bevestigt in de menu's (de andere gaat terug).")
t("Bot match", "Partida con bots", "Match contre des bots", "Partida com bots", "Match gegen Bots", "Partita con i bot", "Матч с ботами", "ボット対戦", "机器人对战", "봇 대전", "Match tegen bots")
t("Deathmatch against five bots", "Combate a muerte contra cinco bots", "Combat à mort contre cinq bots", "Mata-mata contra cinco bots", "Deathmatch gegen fünf Bots", "Deathmatch contro cinque bot", "Смертельный бой против пяти ботов", "5体のボットとのデスマッチ", "与五个机器人的死亡竞赛", "봇 다섯과의 데스매치", "Deathmatch tegen vijf bots")
t("Map: {0}", "Mapa: {0}", "Carte : {0}", "Mapa: {0}", "Karte: {0}", "Mappa: {0}", "Карта: {0}", "マップ：{0}", "地图：{0}", "맵: {0}", "Map: {0}")
t("Left and right change the map. Whoever gets 20 frags first wins it.",
  "Izquierda y derecha cambian el mapa. Gana quien llegue primero a 20 bajas.",
  "Gauche et droite changent de carte. Le premier à 20 éliminations gagne.",
  "Esquerda e direita mudam o mapa. Vence quem chegar primeiro a 20 abates.",
  "Links und rechts wechseln die Karte. Wer zuerst 20 Frags hat, gewinnt.",
  "Sinistra e destra cambiano la mappa. Vince chi arriva prima a 20 uccisioni.",
  "Влево и вправо меняют карту. Побеждает тот, кто первым наберёт 20 фрагов.",
  "左右でマップを変えます。先に 20 フラグ取った人の勝ちです。",
  "左右键切换地图。先获得 20 次击杀者获胜。",
  "왼쪽과 오른쪽으로 맵을 바꿉니다. 먼저 20킬을 달성하면 승리합니다.",
  "Links en rechts wisselen de map. Wie het eerst 20 frags heeft, wint.")
t("With id Software's own game code. Its saves are kept apart.",
  "Con el código de juego oficial de id Software. Sus partidas se guardan aparte.",
  "Avec le code de jeu officiel d'id Software. Ses sauvegardes sont à part.",
  "Com o código de jogo oficial da id Software. Seus jogos salvos ficam à parte.",
  "Mit dem offiziellen Spielcode von id Software. Seine Spielstände liegen getrennt.",
  "Con il codice di gioco ufficiale di id Software. I suoi salvataggi sono a parte.",
  "С официальным игровым кодом id Software. Его сохранения хранятся отдельно.",
  "id Software 公式のゲームコードで動きます。セーブデータは別です。",
  "使用 id Software 官方游戏代码。其存档单独保存。",
  "id Software의 공식 게임 코드로 동작합니다. 저장 데이터는 따로 보관됩니다.",
  "Met de officiële gamecode van id Software. De opslagbestanden staan apart.")
t("Enemies and rules", "Enemigos y reglas", "Ennemis et règles", "Inimigos e regras", "Gegner und Regeln", "Nemici e regole", "Враги и правила", "敵とルール", "敌人与规则", "적과 규칙", "Vijanden en regels")
t("The code that moves the enemies, weapons and bosses of the enhanced edition. id Software: the official one, new here. Each has its own saves.",
  "El código que mueve a los enemigos, las armas y los jefes de la edición mejorada. id Software: el oficial, nuevo aquí. Cada uno tiene sus propias partidas.",
  "Le code qui anime les ennemis, les armes et les boss de l'édition améliorée. id Software : l'officiel, nouveau ici. Chacun a ses propres sauvegardes.",
  "O código que move os inimigos, as armas e os chefes da edição aprimorada. id Software: o oficial, novo aqui. Cada um tem seus próprios jogos salvos.",
  "Der Code für Gegner, Waffen und Bosse der verbesserten Edition. id Software: der offizielle, hier neu. Jeder hat eigene Spielstände.",
  "Il codice che muove nemici, armi e boss dell'edizione migliorata. id Software: quello ufficiale, nuovo qui. Ognuno ha i propri salvataggi.",
  "Код, который управляет врагами, оружием и боссами улучшенного издания. id Software: официальный, здесь новый. У каждого свои сохранения.",
  "強化版の敵、武器、ボスを動かすコードです。id Software は公式のもので、ここでは新機能です。セーブデータは別々です。",
  "控制增强版中敌人、武器和首领的代码。id Software 为官方代码，在此为新增。两者的存档各自独立。",
  "향상판의 적, 무기, 보스를 움직이는 코드입니다. id Software는 공식 코드이며 여기서는 새로 추가되었습니다. 저장 데이터는 따로 보관됩니다.",
  "De code die de vijanden, wapens en bazen van de verbeterde editie aanstuurt. id Software: de officiële, hier nieuw. Elk heeft eigen opslagbestanden.")
t("Graphics API", "API gráfica", "API graphique", "API gráfica", "Grafik-API", "API grafica", "Графический API", "グラフィックスAPI", "图形 API", "그래픽 API", "Grafische API")
t("Both run on the console's Vulkan driver through Zink. OpenGL ES 3 is the default; try OpenGL if a map looks wrong.",
  "Ambas funcionan sobre el controlador Vulkan de la consola mediante Zink. OpenGL ES 3 es la predeterminada; prueba OpenGL si un mapa se ve mal.",
  "Les deux passent par le pilote Vulkan de la console grâce à Zink. OpenGL ES 3 est le choix par défaut ; essayez OpenGL si une carte s'affiche mal.",
  "Ambas rodam no driver Vulkan do console por meio do Zink. OpenGL ES 3 é o padrão; tente OpenGL se um mapa aparecer errado.",
  "Beide laufen über Zink auf dem Vulkan-Treiber der Konsole. Standard ist OpenGL ES 3; probiere OpenGL, wenn eine Karte falsch aussieht.",
  "Entrambe girano sul driver Vulkan della console tramite Zink. OpenGL ES 3 è quella predefinita; prova OpenGL se una mappa appare sbagliata.",
  "Оба работают на Vulkan-драйвере консоли через Zink. По умолчанию OpenGL ES 3; попробуйте OpenGL, если карта выглядит неправильно.",
  "どちらも Zink を通して本体の Vulkan ドライバーで動きます。標準は OpenGL ES 3 です。表示がおかしいマップでは OpenGL を試してください。",
  "两者都通过 Zink 运行在主机的 Vulkan 驱动上。默认为 OpenGL ES 3；若地图显示异常可试试 OpenGL。",
  "둘 다 Zink를 통해 본체의 Vulkan 드라이버에서 동작합니다. 기본은 OpenGL ES 3이며, 맵이 이상하게 보이면 OpenGL을 써 보세요.",
  "Beide draaien via Zink op de Vulkan-driver van de console. OpenGL ES 3 is de standaard; probeer OpenGL als een map er verkeerd uitziet.")
t("After quitting", "Al salir", "En quittant", "Ao sair", "Nach dem Beenden", "All'uscita", "После выхода", "終了後", "退出后", "종료 후", "Na afsluiten")
t("Back to the homebrew menu", "Volver al menú homebrew", "Retour au menu homebrew", "Voltar ao menu homebrew", "Zurück zum Homebrew-Menü", "Torna al menu homebrew", "Назад в меню homebrew", "Homebrewメニューに戻る", "返回自制软件菜单", "홈브루 메뉴로 돌아가기", "Terug naar het homebrew-menu")
t("Back to this launcher (experimental)", "Volver a este lanzador (experimental)", "Retour à ce lanceur (expérimental)", "Voltar a este iniciador (experimental)", "Zurück zu diesem Launcher (experimentell)", "Torna a questo launcher (sperimentale)", "Назад в этот лаунчер (экспериментально)", "このランチャーに戻る（実験的）", "返回本启动器（实验性）", "이 런처로 돌아가기(실험적)", "Terug naar deze launcher (experimenteel)")
t("Coming back to the launcher starts the program again through the homebrew loader, which is not proven on Switch 2 yet.",
  "Volver al lanzador reinicia el programa a través del cargador homebrew, algo que aún no está probado en Switch 2.",
  "Revenir au lanceur relance le programme via le chargeur homebrew, ce qui n'est pas encore éprouvé sur Switch 2.",
  "Voltar ao iniciador reinicia o programa pelo carregador homebrew, o que ainda não foi comprovado no Switch 2.",
  "Die Rückkehr zum Launcher startet das Programm über den Homebrew-Loader neu; das ist auf der Switch 2 noch nicht erprobt.",
  "Tornare al launcher riavvia il programma tramite il loader homebrew, cosa non ancora verificata su Switch 2.",
  "Возврат в лаунчер перезапускает программу через загрузчик homebrew; на Switch 2 это ещё не проверено.",
  "ランチャーに戻ると、Homebrewローダーでプログラムを再起動します。Switch 2 ではまだ確認されていません。",
  "返回启动器会通过自制软件加载器重新启动程序，这在 Switch 2 上尚未验证。",
  "런처로 돌아가면 홈브루 로더로 프로그램을 다시 시작합니다. Switch 2에서는 아직 검증되지 않았습니다.",
  "Terug naar de launcher start het programma opnieuw via de homebrew-loader; dat is op Switch 2 nog niet bewezen.")
t("Logging", "Registro", "Journal", "Registro", "Protokoll", "Registro", "Журнал", "ログ", "日志", "로그", "Logboek")
t("Normal keeps quake2.log and quake2-err.log, plus the last three sessions in logs/. Verbose adds more detail for bug reports. Off writes nothing except a crash report.",
  "Normal guarda quake2.log y quake2-err.log, y las tres últimas sesiones en logs/. Detallado añade más información para reportar errores. Apagado no escribe nada salvo un informe de fallo.",
  "Normal conserve quake2.log et quake2-err.log, plus les trois dernières sessions dans logs/. Détaillé ajoute plus d'informations pour les rapports de bug. Désactivé n'écrit rien sauf un rapport de plantage.",
  "Normal guarda quake2.log e quake2-err.log, mais as três últimas sessões em logs/. Detalhado acrescenta mais informação para relatar erros. Desligado não grava nada além de um relatório de falha.",
  "Normal behält quake2.log und quake2-err.log sowie die letzten drei Sitzungen in logs/. Ausführlich fügt mehr Details für Fehlerberichte hinzu. Aus schreibt nichts außer einem Absturzbericht.",
  "Normale conserva quake2.log e quake2-err.log, più le ultime tre sessioni in logs/. Dettagliato aggiunge più dettagli per le segnalazioni. Spento non scrive nulla tranne un rapporto di crash.",
  "Обычный хранит quake2.log и quake2-err.log и три последних сеанса в logs/. Подробный добавляет детали для отчётов об ошибках. Выключен — пишется только отчёт о сбое.",
  "標準は quake2.log と quake2-err.log、および直近3回分を logs/ に残します。詳細はバグ報告用の情報を追加します。オフはクラッシュレポート以外を書きません。",
  "普通：保留 quake2.log 和 quake2-err.log，以及 logs/ 中最近三次的记录。详细：为错误报告添加更多信息。关闭：除崩溃报告外不写入任何内容。",
  "보통은 quake2.log와 quake2-err.log, 그리고 최근 세 번의 기록을 logs/에 남깁니다. 자세히는 버그 보고용 정보를 더합니다. 끔은 충돌 보고서 외에는 아무것도 쓰지 않습니다.",
  "Normaal bewaart quake2.log en quake2-err.log, plus de laatste drie sessies in logs/. Uitgebreid voegt meer details toe voor foutmeldingen. Uit schrijft niets behalve een crashrapport.")
t("CREDITS", "CRÉDITOS", "CRÉDITS", "CRÉDITOS", "MITWIRKENDE", "RICONOSCIMENTI", "АВТОРЫ", "クレジット", "制作人员", "제작진", "CREDITS")
t("Q2PRO by Andrey Nazarov and contributors; Quake II game code by id Software (GPLv2).",
  "Q2PRO de Andrey Nazarov y colaboradores; código de juego de Quake II de id Software (GPLv2).",
  "Q2PRO par Andrey Nazarov et ses contributeurs ; code de jeu de Quake II par id Software (GPLv2).",
  "Q2PRO de Andrey Nazarov e colaboradores; código de jogo de Quake II da id Software (GPLv2).",
  "Q2PRO von Andrey Nazarov und Mitwirkenden; Quake-II-Spielcode von id Software (GPLv2).",
  "Q2PRO di Andrey Nazarov e collaboratori; codice di gioco di Quake II di id Software (GPLv2).",
  "Q2PRO: Андрей Назаров и соавторы; игровой код Quake II: id Software (GPLv2).",
  "Q2PRO：Andrey Nazarov ほか。Quake II のゲームコード：id Software（GPLv2）。",
  "Q2PRO：Andrey Nazarov 及贡献者；Quake II 游戏代码：id Software（GPLv2）。",
  "Q2PRO: Andrey Nazarov 외 기여자, Quake II 게임 코드: id Software (GPLv2).",
  "Q2PRO door Andrey Nazarov en bijdragers; spelcode van Quake II door id Software (GPLv2).")
t("Mission packs' original code from Yamagi Quake II. Fonts: OFL.",
  "Código original de los packs de misiones de Yamagi Quake II. Fuentes: OFL.",
  "Code d'origine des extensions issu de Yamagi Quake II. Polices : OFL.",
  "Código original dos pacotes de missões do Yamagi Quake II. Fontes: OFL.",
  "Originalcode der Missionspakete aus Yamagi Quake II. Schriften: OFL.",
  "Codice originale delle espansioni da Yamagi Quake II. Caratteri: OFL.",
  "Оригинальный код дополнений из Yamagi Quake II. Шрифты: OFL.",
  "ミッションパックのオリジナルコードは Yamagi Quake II より。フォント：OFL。",
  "任务包原版代码来自 Yamagi Quake II。字体：OFL。",
  "미션 팩의 오리지널 코드는 Yamagi Quake II에서. 글꼴: OFL.",
  "Originele code van de missiepakketten uit Yamagi Quake II. Lettertypen: OFL.")
t("{0} port built on {1}.", "Port para {0} construido sobre {1}.", "Portage {0} basé sur {1}.", "Port para {0} feito sobre {1}.", "{0}-Port auf Basis von {1}.", "Port per {0} basato su {1}.", "Порт для {0} на основе {1}.", "{1} を使った {0} 移植版。", "基于 {1} 的 {0} 移植版。", "{1} 기반 {0} 포트.", "{0}-port gebouwd op {1}.")
t("libounce and OunceVK", "libounce y OunceVK", "libounce et OunceVK", "libounce e OunceVK", "libounce und OunceVK", "libounce e OunceVK", "libounce и OunceVK", "libounce と OunceVK", "libounce 和 OunceVK", "libounce 및 OunceVK", "libounce en OunceVK")
t("libnx and Mesa", "libnx y Mesa", "libnx et Mesa", "libnx e Mesa", "libnx und Mesa", "libnx e Mesa", "libnx и Mesa", "libnx と Mesa", "libnx 和 Mesa", "libnx 및 Mesa", "libnx en Mesa")
t("Quake II stopped. Details are in %s%s", "Quake II se detuvo. Los detalles están en %s%s", "Quake II s'est arrêté. Détails dans %s%s", "Quake II parou. Os detalhes estão em %s%s", "Quake II wurde beendet. Details stehen in %s%s", "Quake II si è fermato. Dettagli in %s%s", "Quake II остановлен. Подробности в %s%s", "Quake II が停止しました。詳細：%s%s", "Quake II 已停止。详情见 %s%s", "Quake II가 멈췄습니다. 자세한 내용: %s%s", "Quake II is gestopt. Details staan in %s%s")
t("60 fps", *(["60 fps"] * 10))
t("120 fps (handheld)", "120 fps (portátil)", "120 fps (portable)", "120 fps (portátil)", "120 fps (Handheld)", "120 fps (portatile)", "120 fps (портативный)", "120 fps（携帯モード）", "120 fps（掌机模式）", "120 fps (휴대 모드)", "120 fps (handheld)")
t("40/30 fps (battery)", "40/30 fps (batería)", "40/30 fps (batterie)", "40/30 fps (bateria)", "40/30 fps (Akku)", "40/30 fps (batteria)", "40/30 fps (батарея)", "40/30 fps（省電力）", "40/30 fps（省电）", "40/30 fps (배터리)", "40/30 fps (batterij)")
t("1440p on a TV, 1080p handheld", "1440p en TV, 1080p en portátil", "1440p sur TV, 1080p en portable", "1440p na TV, 1080p no portátil", "1440p am TV, 1080p im Handheld", "1440p su TV, 1080p in portatile", "1440p на ТВ, 1080p в портативном", "TVで1440p、携帯で1080p", "电视 1440p，掌机 1080p", "TV 1440p, 휴대 1080p", "1440p op tv, 1080p handheld")
t("Off", "Apagado", "Désactivé", "Desligado", "Aus", "Spento", "Выкл.", "オフ", "关闭", "끔", "Uit")
t("On", "Encendido", "Activé", "Ligado", "An", "Acceso", "Вкл.", "オン", "开启", "켬", "Aan")
t("Always on", "Siempre activo", "Toujours actif", "Sempre ligado", "Immer an", "Sempre attivo", "Всегда", "常にオン", "始终开启", "항상 켬", "Altijd aan")
t("While ZL is held", "Mientras se pulsa ZL", "Avec ZL maintenu", "Com ZL pressionado", "Solange ZL gehalten wird", "Con ZL premuto", "Пока зажата ZL", "ZLを押している間", "按住 ZL 时", "ZL을 누르는 동안", "Terwijl ZL is ingedrukt")
t("Normal", "Normal", "Normal", "Normal", "Normal", "Normale", "Обычный", "標準", "普通", "보통", "Normaal")
t("Verbose", "Detallado", "Détaillé", "Detalhado", "Ausführlich", "Dettagliato", "Подробный", "詳細", "详细", "자세히", "Uitgebreid")
t("Easy", "Fácil", "Facile", "Fácil", "Leicht", "Facile", "Лёгкий", "イージー", "简单", "쉬움", "Makkelijk")
t("Medium", "Normal", "Moyen", "Médio", "Mittel", "Medio", "Средний", "ノーマル", "中等", "보통", "Gemiddeld")
t("Hard", "Difícil", "Difficile", "Difícil", "Schwer", "Difficile", "Тяжёлый", "ハード", "困难", "어려움", "Moeilijk")
t("Nightmare", "Pesadilla", "Cauchemar", "Pesadelo", "Albtraum", "Incubo", "Кошмар", "ナイトメア", "噩梦", "악몽", "Nachtmerrie")
t("Exit", "Salir", "Quitter", "Sair", "Beenden", "Esci", "Выход", "終了", "退出", "종료", "Afsluiten")
t("Open", "Abrir", "Ouvrir", "Abrir", "Öffnen", "Apri", "Открыть", "開く", "打开", "열기", "Openen")
t("Play", "Jugar", "Jouer", "Jogar", "Spielen", "Gioca", "Играть", "プレイ", "开始", "플레이", "Spelen")
t("Skill", "Dificultad", "Difficulté", "Dificuldade", "Schwierigkeit", "Difficoltà", "Сложность", "難易度", "难度", "난이도", "Moeilijkheid")
t("Tabs", "Pestañas", "Onglets", "Abas", "Reiter", "Schede", "Вкладки", "タブ", "标签页", "탭", "Tabbladen")
t("Play this map", "Jugar este mapa", "Jouer cette carte", "Jogar este mapa", "Diese Karte spielen", "Gioca questa mappa", "Играть на этой карте", "このマップで遊ぶ", "玩这张地图", "이 맵 플레이", "Deze map spelen")
t("Back", "Atrás", "Retour", "Voltar", "Zurück", "Indietro", "Назад", "戻る", "返回", "뒤로", "Terug")
t("Change", "Cambiar", "Modifier", "Mudar", "Ändern", "Cambia", "Изменить", "変更", "更改", "변경", "Wijzigen")
t("Yamagi Quake II Remaster's game code plays the re-release's units; it is still in development, so some effects and rare map features are missing.",
  "El código de juego de Yamagi Quake II Remaster juega las unidades de la reedición; aún está en desarrollo, así que faltan algunos efectos y detalles poco comunes de los mapas.",
  "Le code de jeu de Yamagi Quake II Remaster fait tourner les unités de la réédition ; il est encore en développement, donc certains effets et détails rares des cartes manquent.",
  "O código de jogo do Yamagi Quake II Remaster roda as unidades do relançamento; ainda está em desenvolvimento, então faltam alguns efeitos e detalhes raros dos mapas.",
  "Der Spielcode von Yamagi Quake II Remaster spielt die Einheiten der Neuauflage; er ist noch in Entwicklung, daher fehlen einige Effekte und seltene Kartendetails.",
  "Il codice di gioco di Yamagi Quake II Remaster fa girare le unità della riedizione; è ancora in sviluppo, quindi mancano alcuni effetti e rari dettagli delle mappe.",
  "Игровой код Yamagi Quake II Remaster запускает части переиздания; он ещё в разработке, поэтому некоторых эффектов и редких деталей карт нет.",
  "Yamagi Quake II Remaster のゲームコードでリマスター版の各ユニットを遊べます。まだ開発中のため、一部の効果やまれなマップ要素がありません。",
  "Yamagi Quake II Remaster 的游戏代码可运行重制版的各单元；它仍在开发中，部分效果和少见的地图功能尚缺。",
  "Yamagi Quake II Remaster의 게임 코드로 리마스터의 유닛을 플레이합니다. 아직 개발 중이라 일부 효과와 드문 맵 기능이 빠져 있습니다.",
  "De spelcode van Yamagi Quake II Remaster speelt de units van de heruitgave; hij is nog in ontwikkeling, dus sommige effecten en zeldzame mapdetails ontbreken.")
t("Added maps", "Mapas agregados", "Cartes ajoutées", "Mapas adicionados", "Hinzugefügte Karten", "Mappe aggiunte", "Добавленные карты", "追加したマップ", "添加的地图", "추가한 맵", "Toegevoegde maps")
t("Maps added to baseq2", "Mapas puestos en baseq2", "Cartes placées dans baseq2", "Mapas colocados em baseq2", "Karten in baseq2", "Mappe messe in baseq2", "Карты в папке baseq2", "baseq2 に入れたマップ", "放在 baseq2 里的地图", "baseq2에 넣은 맵", "Maps in baseq2")
t("Vulkan is the default. OpenGL ES 3 is Yamagi's other renderer, through Zink: try it if a map looks wrong or stops with Vulkan.",
  "Vulkan es la opción predeterminada. OpenGL ES 3 es el otro motor gráfico de Yamagi, mediante Zink: pruébalo si un mapa se ve mal o se cierra con Vulkan.",
  "Vulkan est le choix par défaut. OpenGL ES 3 est l'autre moteur de rendu de Yamagi, via Zink : essayez-le si une carte s'affiche mal ou s'arrête avec Vulkan.",
  "Vulkan é o padrão. OpenGL ES 3 é o outro renderizador do Yamagi, por meio do Zink: tente-o se um mapa aparecer errado ou fechar com Vulkan.",
  "Standard ist Vulkan. OpenGL ES 3 ist Yamagis anderer Renderer, über Zink: probiere ihn, wenn eine Karte mit Vulkan falsch aussieht oder abbricht.",
  "Vulkan è quella predefinita. OpenGL ES 3 è l'altro renderer di Yamagi, tramite Zink: provalo se una mappa appare sbagliata o si chiude con Vulkan.",
  "По умолчанию Vulkan. OpenGL ES 3 — другой рендерер Yamagi, через Zink: попробуйте его, если карта с Vulkan выглядит неправильно или закрывается.",
  "標準は Vulkan です。OpenGL ES 3 は Yamagi のもう一つのレンダラーで、Zink を通して動きます。Vulkan で表示がおかしい、または止まるマップで試してください。",
  "默认使用 Vulkan。OpenGL ES 3 是 Yamagi 的另一个渲染器，通过 Zink 运行：如果某张地图在 Vulkan 下显示异常或崩溃，可以试试它。",
  "기본값은 Vulkan입니다. OpenGL ES 3는 Zink를 통해 동작하는 Yamagi의 다른 렌더러입니다. Vulkan에서 맵이 이상하게 보이거나 멈추면 사용해 보세요.",
  "Vulkan is de standaard. OpenGL ES 3 is Yamagi's andere renderer, via Zink: probeer die als een map er met Vulkan verkeerd uitziet of stopt.")
t("Yamagi Quake II Remaster by the Yamagi Quake II team; Quake II game code by id Software (GPLv2).",
  "Yamagi Quake II Remaster del equipo de Yamagi Quake II; código de juego de Quake II de id Software (GPLv2).",
  "Yamagi Quake II Remaster par l'équipe de Yamagi Quake II ; code de jeu de Quake II par id Software (GPLv2).",
  "Yamagi Quake II Remaster da equipe do Yamagi Quake II; código de jogo de Quake II da id Software (GPLv2).",
  "Yamagi Quake II Remaster vom Yamagi-Quake-II-Team; Quake-II-Spielcode von id Software (GPLv2).",
  "Yamagi Quake II Remaster del team di Yamagi Quake II; codice di gioco di Quake II di id Software (GPLv2).",
  "Yamagi Quake II Remaster: команда Yamagi Quake II; игровой код Quake II: id Software (GPLv2).",
  "Yamagi Quake II Remaster：Yamagi Quake II チーム。Quake II のゲームコード：id Software（GPLv2）。",
  "Yamagi Quake II Remaster：Yamagi Quake II 团队；Quake II 游戏代码：id Software（GPLv2）。",
  "Yamagi Quake II Remaster: Yamagi Quake II 팀, Quake II 게임 코드: id Software (GPLv2).",
  "Yamagi Quake II Remaster door het Yamagi Quake II-team; spelcode van Quake II door id Software (GPLv2).")
t("Vulkan renderer from vkQuake2 (Kondrak). Fonts: OFL.",
  "Renderizador Vulkan de vkQuake2 (Kondrak). Fuentes: OFL.",
  "Moteur de rendu Vulkan issu de vkQuake2 (Kondrak). Polices : OFL.",
  "Renderizador Vulkan do vkQuake2 (Kondrak). Fontes: OFL.",
  "Vulkan-Renderer aus vkQuake2 (Kondrak). Schriften: OFL.",
  "Renderer Vulkan da vkQuake2 (Kondrak). Caratteri: OFL.",
  "Рендерер Vulkan из vkQuake2 (Kondrak). Шрифты: OFL.",
  "Vulkan レンダラーは vkQuake2（Kondrak）より。フォント：OFL。",
  "Vulkan 渲染器来自 vkQuake2（Kondrak）。字体：OFL。",
  "Vulkan 렌더러는 vkQuake2(Kondrak)에서. 글꼴: OFL.",
  "Vulkan-renderer uit vkQuake2 (Kondrak). Lettertypen: OFL.")

def c(s):
    return '"' + s.replace('\n', '\\n') + '"'
out = ["// Translations of the Quake II launcher's texts, keyed by the English text (see nx_i18n.h). Written by make_i18n.py.",
       "// Columns: English, Spanish (Latin America), French, Portuguese (Brazil), German, Italian, Russian, Japanese,",
       "// Simplified Chinese, Korean, Dutch. A '|' separates plural forms for N(): one|other, or one|few|many in Russian;",
       "// Japanese, Chinese and Korean have one form. Unit names (The Reckoning...) stay as the games call them.", ""]
seen = set()
for cols in S:
    if cols[0] in seen: continue
    seen.add(cols[0])
    out.append("{ { " + (",\n\t").join(c(x) for x in cols) + " } },")
open(sys.argv[1], 'w', encoding='utf-8').write("\n".join(out) + "\n")
print(len(seen), "strings")
