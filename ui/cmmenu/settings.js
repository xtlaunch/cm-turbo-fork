window.cmSettings = (() => {
  let api = null, data = null, cat = "game", query = "", openDd = "", noteT = 0, root = null, bench = null, benchSel = 0, benchAsk = false;
  const pending = new Map();

  const pct = v => `${Math.round(v)}%`;
  const fx2 = v => Number(v).toFixed(2).replace(".", ",");
  const fx1 = v => Number(v).toFixed(1).replace(".", ",");

  const FPS = [[45, "45"], [60, "60"], [75, "75"], [100, "100"], [120, "120"], [144, "144"], [165, "165"], [240, "240"], [300, "300"], [0, "Bez limitu"]];
  const SWATCH = ["172 213 254", "255 255 255", "200 200 200", "120 120 120", "0 0 0", "168 85 247", "138 43 226", "47 125 225", "42 160 181", "22 163 116", "196 134 26", "212 85 60", "209 68 127", "61 204 126", "242 177 56", "229 83 75"];

  const PRESETS = {
    weak: { t: "Bardzo niska", v: { weak: true, tex: 3, autodraw: true, aa: 1, fsr: 4, look: false, fx: 0, draw: 0, aniso: 0, mip: true, shadows: false, grass: false, haze: false, smoke: false, pedshadows: false, blur: false, coronas: false, hdveh: false, hdped: false, fardraw: false, vehopt: true, moreobj: false } },
    low: { t: "Niska", v: { weak: false, fx: 0, draw: 0, aniso: 0, mip: false, shadows: false, grass: false, haze: false, smoke: false, pedshadows: false, blur: false, coronas: false, hdveh: false, hdped: false, fardraw: false, vehopt: true, moreobj: false } },
    mid: { t: "Średnia", v: { weak: false, fx: 1, draw: 35, aniso: 1, mip: true, shadows: false, grass: true, haze: false, smoke: true, pedshadows: false, blur: false, coronas: false, hdveh: false, hdped: false, fardraw: false, vehopt: true, moreobj: false } },
    high: { t: "Wysoka", v: { weak: false, fx: 2, draw: 70, aniso: 2, mip: true, shadows: false, grass: true, haze: true, smoke: true, pedshadows: true, blur: true, coronas: false, hdveh: false, hdped: false, fardraw: false, vehopt: true, moreobj: false } },
    ultra: { t: "Bardzo wysoka", v: { weak: false, fx: 3, draw: 100, aniso: 99, mip: true, shadows: true, grass: true, haze: true, smoke: true, pedshadows: true, blur: true, coronas: true, hdveh: true, hdped: true, fardraw: true, vehopt: true, moreobj: true } }
  };

  const CATS = [
    { id: "game", t: "Gra", ic: "play", sec: [
      { t: "Profil", rows: [
        { k: "nick", type: "text", t: "Nick", d: "Tak widzą cię inni gracze. Od 1 do 22 znaków, bez spacji i polskich liter." }
      ] },
      { t: "Serwery i prywatność", rows: [
        { k: "screen_upload", type: "sw", t: "Zrzuty ekranu dla serwera", d: "Serwer może pobrać zrzut twojego ekranu, na przykład na prośbę administracji." },
        { k: "ext_sounds", type: "sw", t: "Dźwięki z internetu", d: "Serwery mogą odtwarzać muzykę i dźwięki z zewnętrznych adresów." },
        { k: "savepw", type: "sw", t: "Zapamiętuj hasła serwerów", d: "Hasło wpisane przy wejściu na serwer zostaje zapisane na tym komputerze." },
        { k: "transferbox", type: "sw", t: "Zawsze pokazuj okno pobierania", d: "Postęp pobierania plików serwera widać także przy małych paczkach." },
        { k: "discord", type: "sw", t: "Status w Discordzie", d: "Znajomi widzą na Discordzie, na jakim serwerze grasz." },
        { k: "steam", type: "sw", t: "Status gry w Steamie", d: "Steam pokazuje, że grasz w GTA San Andreas." },
        { k: "photos", type: "sw", t: "Zdjęcia z aparatu w Dokumentach", d: "Zdjęcia zrobione aparatem w grze trafiają do folderu Dokumenty." }
      ] },
      { t: "Mapa F11", rows: [
        { k: "mapalpha", type: "range", min: 0, max: 100, f: pct, t: "Krycie mapy" },
        { k: "mapimage", type: "seg", o: [[0, "1024 px"], [1, "2048 px"]], t: "Rozdzielczość mapy", d: "Większa jest ostrzejsza, ale zajmuje więcej pamięci." }
      ] }
    ] },
    { id: "gfx", t: "Grafika", ic: "monitor", sec: [
      { t: "Ekran", rows: [
        { k: "vmode", type: "res", t: "Rozdzielczość", restart: true },
        { k: "dispmode", type: "seg", o: [[0, "Pełny ekran"], [1, "Okno"], [2, "Bez ramki"], [3, "Bez ramki, pulpit"]], t: "Tryb wyświetlania", restart: true },
        { k: "fps", type: "dd", o: FPS, t: "Limit klatek", d: "Serwer może ustawić niższy limit." },
        { k: "bgfps", type: "sw", t: "Mniej klatek w tle", d: "Gdy gra nie jest aktywnym oknem, działa w 30 klatkach i nie obciąża komputera, kiedy robisz coś innego." },
        { k: "fov", type: "range", min: 70, max: 90, step: 5, f: v => `${v}°`, t: "Pole widzenia" },
        { k: "aspect", type: "seg", o: [[0, "Auto"], [1, "4:3"], [2, "16:10"], [3, "16:9"]], t: "Proporcje obrazu" },
        { k: "hudmatch", type: "sw", t: "HUD dopasowany do proporcji" },
        { k: "monitor", type: "mon", t: "Monitor", restart: true, need: d => (d.monitors || []).length > 1, why: "Masz jeden monitor." },
        { k: "fsmin", type: "sw", t: "Minimalizowanie pełnoekranowe", d: "Przy kilku monitorach gra na pełnym ekranie chowa się, gdy klikniesz okno na innym monitorze." },
        { k: "unsafe", type: "sw", t: "Rozdzielczości większe niż pulpit", d: "Pokazuje na liście tryby, których monitor może nie obsłużyć." }
      ] },
      { t: "Jakość", presets: true, rows: [
        { k: "weak", type: "sw", t: "Tryb słabego komputera", d: "Tekstury z serwera zmniejszone do 256 px, a zasięg widzenia skraca się mocniej przy spadkach klatek. Najwięcej daje razem z profilem Bardzo niska." },
        { k: "draw", type: "range", min: 0, max: 100, f: pct, t: "Zasięg widzenia" },
        { k: "autodraw", type: "sw", t: "Automatyczny zasięg widzenia", d: "Gdy klatek jest mniej niż 50, gra najpierw wyłącza daleki zasięg rysowania, a poniżej 35 skraca zasięg widzenia. Gdy klatki wrócą, przywraca twoje ustawienia.", need: d => !d.weak, why: "Tryb słabego komputera ma go zawsze włączony." },
        { k: "tex", type: "seg", o: [[0, "Auto"], [1, "Pełne"], [2, "512 px"], [3, "256 px"]], t: "Tekstury z serwera", d: "Mniejsze tekstury zajmują mniej pamięci karty graficznej. Auto zmniejsza je do 512 px na kartach z 2 GB pamięci lub mniej. Zmiana działa po ponownym wejściu na serwer.", need: d => !d.weak, why: "Tryb słabego komputera ustawia 256 px." },
        { k: "vehopt", type: "sw", t: "Optymalizacja aut", d: "Łączy takie same części auta, żeby gra rysowała mniej elementów. Działa dla modeli wczytanych po włączeniu." },
        { k: "fardraw", type: "sw", t: "Daleki zasięg rysowania", d: "Budynki, drzewa i miasto widać z dużo większej odległości. Mocniej obciąża procesor i zabiera sporo klatek." },
        { k: "moreobj", type: "sw", t: "Więcej obiektów mapy", d: "Gra trzyma naraz 1000 obiektów z map serwera zamiast 500, jak w zwykłym MTA. Na gęstych mapach mniej rzeczy znika w oddali, ale klatek jest mniej. Zmiana działa po ponownym wejściu na serwer." },
        { k: "fx", type: "seg", o: [[0, "Niska"], [1, "Średnia"], [2, "Wysoka"], [3, "Bardzo wysoka"]], t: "Jakość efektów" },
        { k: "aniso", type: "aniso", t: "Filtrowanie anizotropowe" },
        { k: "aa", type: "seg", o: [[1, "Wył."], [2, "1x"], [3, "2x"], [4, "3x"]], t: "Wygładzanie krawędzi", restart: true },
        { k: "fxaa", type: "sw", t: "Wygładzanie FXAA", d: "Szybkie wygładzanie krawędzi świata, działa od razu bez restartu. Lekko zmiękcza obraz, a HUD i okna zostają ostre." },
        { k: "fsr", type: "seg", o: [[0, "Wył."], [1, "77%"], [2, "67%"], [3, "59%"], [4, "50%"]], t: "Skalowanie świata FSR", d: "Świat rysuje się w podanym procencie rozdzielczości ekranu i jest wyostrzany przez AMD FSR 1, a HUD, czat i okna zostają w pełnej ostrości. Daje więcej klatek tylko wtedy, gdy kartę graficzną ogranicza rozdzielczość.", need: d => d.aa <= 1, why: "Działa przy wyłączonym wygładzaniu krawędzi." },
        { k: "mip", type: "sw", t: "Mipmapping" }
      ] },
      { t: "Efekty", rows: [
        { k: "look", type: "sw", t: "Żywszy wygląd świata", d: "Żywsze kolory, poświata jasnych miejsc i filmowe przejście świateł w cień. Zmienia tylko świat, HUD i okna zostają bez zmian." },
        { k: "look_bloom", type: "range", min: 0, max: 100, f: pct, t: "Poświata", need: d => d.look, why: "Działa przy włączonym żywszym wyglądzie świata." },
        { k: "look_vib", type: "range", min: 0, max: 100, f: pct, t: "Nasycenie kolorów", need: d => d.look, why: "Działa przy włączonym żywszym wyglądzie świata." },
        { k: "shadows", type: "sw", t: "Cienie wolumetryczne", d: "Mocno obciąża kartę graficzną.", need: d => d.fx > 0, why: "Wymaga jakości efektów co najmniej średniej." },
        { k: "pedshadows", type: "sw", t: "Dynamiczne cienie postaci", need: d => d.fx >= 2, why: "Wymaga jakości efektów co najmniej wysokiej." },
        { k: "grass", type: "sw", t: "Trawa", need: d => d.fx > 0, why: "Wymaga jakości efektów co najmniej średniej." },
        { k: "haze", type: "sw", t: "Falowanie powietrza" },
        { k: "smoke", type: "sw", t: "Dym spod opon" },
        { k: "blur", type: "sw", t: "Rozmycie w ruchu" },
        { k: "coronas", type: "sw", t: "Odbicia świateł w deszczu" },
        { k: "hdveh", type: "sw", t: "Pojazdy w wysokich detalach" },
        { k: "hdped", type: "sw", t: "Postacie w wysokich detalach" }
      ] }
    ] },
    { id: "img", t: "Obraz", ic: "sun", sec: [
      { t: "Jasność", rows: [
        { k: "bright", type: "range", min: 0, max: 100, f: pct, t: "Jasność gry" }
      ] },
      { t: "Korekta kolorów", rows: [
        { k: "pfx_win", type: "sw", t: "W oknie i bez ramki" },
        { k: "pfx_fs", type: "sw", t: "Na pełnym ekranie" },
        { k: "gamma", type: "fx", on: "gamma_on", t: "Gamma" },
        { k: "brightx", type: "fx", on: "brightx_on", t: "Jasność obrazu" },
        { k: "contrast", type: "fx", on: "contrast_on", t: "Kontrast" },
        { k: "sat", type: "fx", on: "sat_on", t: "Nasycenie" }
      ] },
      { t: "Daltonizm", rows: [
        { k: "cvd", type: "seg", o: [[0, "Wył."], [1, "Czerwony"], [2, "Zielony"], [3, "Niebieski"]], t: "Tryb dla daltonistów", d: "Wybierz kolor, którego nie rozróżniasz. Gra przesuwa go w odcienie, które widzisz, na całym obrazie razem z HUD-em i oknami." }
      ] }
    ] },
    { id: "snd", t: "Dźwięk", ic: "volume", sec: [
      { t: "Głośność", rows: [
        { k: "vol_master", type: "range", min: 0, max: 100, f: pct, t: "Główna" },
        { k: "vol_radio", type: "range", min: 0, max: 100, f: pct, t: "Radio" },
        { k: "vol_sfx", type: "range", min: 0, max: 100, f: pct, t: "Efekty" },
        { k: "vol_mta", type: "range", min: 0, max: 100, f: pct, t: "Dźwięki serwera" },
        { k: "vol_voice", type: "range", min: 0, max: 100, f: pct, t: "Czat głosowy" },
        { k: "vol_menu", type: "range", min: 0, max: 100, f: pct, t: "Dźwięki menu", d: "Kliknięcia i przejścia w tym menu. Przy 0 menu jest ciche." }
      ] },
      { t: "Po zminimalizowaniu gry", rows: [
        { k: "mute_master", type: "sw", t: "Wycisz wszystko" },
        { k: "mute_radio", type: "sw", t: "Wycisz radio", need: d => !d.mute_master, why: "Wszystko jest już wyciszane." },
        { k: "mute_sfx", type: "sw", t: "Wycisz efekty", need: d => !d.mute_master, why: "Wszystko jest już wyciszane." },
        { k: "mute_mta", type: "sw", t: "Wycisz dźwięki serwera", need: d => !d.mute_master, why: "Wszystko jest już wyciszane." },
        { k: "mute_voice", type: "sw", t: "Wycisz czat głosowy", need: d => !d.mute_master, why: "Wszystko jest już wyciszane." }
      ] },
      { t: "Radio", rows: [
        { k: "radio_eq", type: "sw", t: "Korektor dźwięku radia" },
        { k: "radio_tune", type: "sw", t: "Automatyczne strojenie" },
        { k: "track_mode", type: "seg", o: [[0, "Radio"], [1, "Losowo"], [2, "Po kolei"]], t: "Własna muzyka", d: "Kolejność utworów z folderu User Tracks." },
        { k: "track_scan", type: "sw", t: "Szukaj nowych utworów przy starcie" }
      ] }
    ] },
    { id: "ctl", t: "Sterowanie", ic: "mouse", sec: [
      { t: "Mysz", rows: [
        { k: "mouse", type: "range", min: 0, max: 100, f: pct, t: "Czułość myszy" },
        { k: "aim", type: "range", min: 0, max: 100, f: pct, t: "Czułość celowania w pionie" },
        { k: "mouse_veh", type: "range", min: 10, max: 300, step: 5, f: pct, t: "Czułość w pojeździe", d: "Mnożnik czułości myszy, gdy kamera jedzie za pojazdem. 100% to tyle samo co pieszo." },
        { k: "mouse_aim", type: "range", min: 10, max: 300, step: 5, f: pct, t: "Czułość przy celowaniu", d: "Mnożnik czułości myszy przy celowaniu z broni, lunety i aparatu. 100% to tyle samo co pieszo." },
        { k: "invert", type: "sw", t: "Odwróć oś pionową" },
        { k: "steer", type: "sw", t: "Kierowanie pojazdem myszą" },
        { k: "fly", type: "sw", t: "Latanie myszą" }
      ] },
      { t: "Opóźnienie", rows: [
        { k: "lowlat", type: "sw", t: "Niskie opóźnienie", d: "Karta graficzna nie trzyma klatek w kolejce, więc ruch myszy szybciej trafia na ekran. Przy grze ograniczonej przez kartę może dać kilka klatek mniej." }
      ] },
      { t: "Pad", rows: [
        { k: "vibra", type: "sw", t: "Wibracje pada", d: "Pad Xbox i zgodne drżą przy zderzeniach, strzałach i wybuchach.", need: d => d.pad, why: "Nie wykryto pada." }
      ] },
      { t: "Układ", rows: [
        { k: "classic", type: "seg", o: [[false, "Standardowy"], [true, "Klasyczny"]], t: "Sterowanie pieszo", d: "Klasyczny działa jak w starszych częściach GTA." }
      ] }
    ] },
    { id: "binds", t: "Bindy", ic: "kbd", sec: [] },
    { id: "chat", t: "Czat", ic: "msg", preview: true, sec: [
      { t: "Wygląd", rows: [
        { k: "chat_font", type: "seg", o: [[0, "Tahoma"], [1, "Verdana"], [2, "Tahoma Bold"], [3, "Arial"]], t: "Czcionka" },
        { k: "chat_lines", type: "range", min: 3, max: 62, f: v => `${v}`, t: "Liczba linii" },
        { k: "chat_sx", type: "scale", axis: 0, t: "Skala w poziomie" },
        { k: "chat_sy", type: "scale", axis: 1, t: "Skala w pionie" },
        { k: "chat_width", type: "range", min: 0.5, max: 4, step: 0.1, f: fx1, t: "Szerokość" },
        { k: "chat_outline", type: "sw", t: "Obrys tekstu" },
        { k: "chat_bg_hide", type: "sw", t: "Ukryj tło, gdy nie piszesz" }
      ] },
      { t: "Kolory", rows: [
        { k: "chat_text_color", type: "color", t: "Tekst", min: 128 },
        { k: "chat_color", type: "color", t: "Tło" },
        { k: "chat_input_text_color", type: "color", t: "Tekst pola wpisywania", min: 128 },
        { k: "chat_input_color", type: "color", t: "Tło pola wpisywania" }
      ] },
      { t: "Położenie", rows: [
        { k: "chat_h", type: "seg", o: [[0, "Lewo"], [1, "Środek"], [2, "Prawo"]], t: "W poziomie" },
        { k: "chat_v", type: "seg", o: [[0, "Góra"], [1, "Środek"], [2, "Dół"]], t: "W pionie" },
        { k: "chat_align", type: "seg", o: [[0, "Do lewej"], [1, "Do prawej"]], t: "Wyrównanie tekstu" },
        { k: "chat_x", type: "range", min: -1, max: 1, step: 0.005, f: v => `${Math.round(v * 100)}%`, t: "Przesunięcie w poziomie" },
        { k: "chat_y", type: "range", min: -1, max: 1, step: 0.005, f: v => `${Math.round(v * 100)}%`, t: "Przesunięcie w pionie" }
      ] },
      { t: "Zachowanie", rows: [
        { k: "chat_fade", type: "sw", t: "Wygaszaj stare linie" },
        { k: "chat_life", type: "range", min: 1, max: 120, f: v => `${v} s`, t: "Wygaszanie po", need: d => d.chat_fade, why: "Włącz wygaszanie starych linii." },
        { k: "chat_fadeout", type: "range", min: 1, max: 10, f: v => `${v} s`, t: "Czas wygaszania", need: d => d.chat_fade, why: "Włącz wygaszanie starych linii." },
        { k: "chat_nick", type: "sw", t: "Uzupełnianie nicków klawiszem TAB" },
        { k: "flash", type: "sw", t: "Serwer może migać oknem gry" },
        { k: "tray", type: "sw", t: "Powiadomienia w zasobniku systemowym" }
      ] }
    ] },
    { id: "adv", t: "Zaawansowane", ic: "cpu", sec: [
      { t: "Wydajność", rows: [
        { k: "priority", type: "seg", o: [[0, "Normalny"], [1, "Podwyższony"], [2, "Wysoki"]], t: "Priorytet procesu" },
        { k: "stream", type: "stream", t: "Pamięć na streaming", d: "Więcej pamięci to mniej doczytywania modeli w trakcie jazdy." },
        { k: "affinity", type: "sw", t: "Odciąż pierwszy rdzeń procesora", d: "Gra nie używa rdzenia 0, na którym działa większość systemu." },
        { k: "clothes", type: "seg", o: [[0, "Wył."], [1, "Auto"], [2, "Wł."]], t: "Szybkie ładowanie ubrań CJ" },
        { k: "perfsched", type: "sw", t: "Priorytet gry w Windows", d: "Windows nie spowalnia gry oszczędzaniem energii, zegar systemu działa co 1 ms, a główny wątek gry pracuje na wydajnych rdzeniach procesora." },
      ] },
      { t: "Sieć i pobieranie", rows: [
        { k: "bspeed", type: "seg", o: [[0, "Wolno"], [1, "Normalnie"], [2, "Szybko"]], t: "Odświeżanie listy serwerów" },
        { k: "single", type: "seg", o: [[0, "Normalnie"], [1, "Jedno połączenie"]], t: "Pobieranie plików serwera", d: "Jedno połączenie pomaga przy słabym internecie." },
        { k: "panim", type: "seg", o: [[0, "Wył."], [1, "Wł."]], t: "Animacja postępu" }
      ] },
      { t: "Strony w grze", rows: [
        { k: "bremote", type: "sw", t: "Strony z internetu", d: "Serwery mogą otwierać strony spoza gry w swoich panelach." },
        { k: "bjs", type: "sw", t: "JavaScript na stronach", need: d => d.bremote, why: "Włącz strony z internetu." },
        { k: "bgpu", type: "sw", t: "GPU dla stron", restart: true },
        { k: "bshared", type: "sw", t: "Panele prosto z karty", d: "Obraz paneli serwera nie przechodzi przez procesor, co zmniejsza spadki FPS przy dużych i ruchomych panelach. Włącza się samo z DXVK.", need: d => d.bgpu && d.addon_dxvk, why: "Włącz GPU dla stron i DXVK.", restart: true }
      ] },
      { t: "System", rows: [
        { k: "dpi", type: "sw", t: "Skalowanie DPI Windowsa", d: "Ostrzejszy obraz na ekranach ze skalowaniem większym niż 100%.", restart: true }
      ] }
    ] },
    { id: "addons", t: "Dodatki", ic: "plug", sec: [
      { t: "Mody wbudowane w CM Turbo", rows: [
        { k: "addon_silentpatch", type: "sw", t: "SilentPatch", d: "Setki poprawek błędów i crashy silnika GTA SA. Autor: Silent (CookiePLMonster), licencja MIT.", restart: true },
        { k: "addon_p2dfx", type: "sw", t: "Project2DFX, dalekie światła", d: "Latarnie i światła miasta widać z daleka. Zasięgu rysowania pilnuje ustawienie w Grafice. Autor: ThirteenAG, licencja GPL-3.0.", restart: true },
        { k: "addon_dxvk", type: "sw", t: "DXVK, grafika przez Vulkan (EKSPERYMENTALNE)", d: "Tłumaczy Direct3D 9 na Vulkan, co odciąża procesor i podnosi FPS. Działa na kartach z Vulkan 1.3, na starszych gra zostaje przy zwykłej grafice. Na kartach AMD domyślnie wyłączony, bo potrafi obniżyć FPS. Autor: Philip Rebohle (doitsujin), licencja zlib.", restart: true }
      ] }
    ] },
    { id: "bench", t: "Benchmark", ic: "signal", sec: [] },
    { id: "about", t: "O programie", ic: "info", sec: [] }
  ];

  const PART_T = {
    gta: "GTA: pozostałe", gta_world: "GTA: logika świata", gta_phys: "GTA: fizyka, pojazdy i pedy", gta_stream: "GTA: wczytywanie modeli", gta_audio: "GTA: dźwięk",
    gta_vis: "GTA: wybór widocznych obiektów", gta_prep: "GTA: cienie, lustra, przygotowanie", gta_scene: "GTA: rysowanie świata", gta_fx: "GTA: efekty i cząsteczki", gta_2d: "GTA: HUD, radar i napisy",
    lua_render: "Lua: eventy renderu", lua_event: "Lua: inne eventy", lua_timer: "Lua: timery", lua_gc: "Lua: sprzątanie pamięci",
    mta: "MTA: elementy, sieć, streamer", dx: "Rysowanie dx i GUI", cef: "Przeglądarki CEF", present: "Oddanie klatki karcie", limit: "Czekanie na limit FPS"
  };

  const MORE = new Set(["steam", "photos", "transferbox", "mapimage", "unsafe", "mip", "hudmatch", "radio_tune", "track_scan", "chat_align", "chat_x", "chat_y", "chat_nick", "flash", "tray", "bspeed", "panim", "dpi"]);
  const INLINE = new Set(["nick", "shadows", "addon_silentpatch", "addon_p2dfx", "addon_dxvk"]);
  const moreOpen = new Set();

  const ROWS = new Map();
  for (const c of CATS) for (const s of c.sec) for (const r of s.rows) ROWS.set(r.k, { ...r, cat: c.id });

  const esc = s => api.esc(s);
  const ic = n => api.ic(n);

  function scaleOf(axis) {
    const p = String(data.chat_scale || "1 1").split(" ");
    return Math.min(3, Math.max(0.5, parseFloat(p[axis]) || 1));
  }

  function valueOf(r) {
    if (r.type === "res") return data.vmode;
    if (r.type === "scale") return scaleOf(r.axis);
    return data[r.k];
  }

  function control(r) {
    const v = valueOf(r), dis = r.need && !r.need(data) ? "disabled" : "";
    switch (r.type) {
      case "sw":
        return `<label class="swl"><input type="checkbox" class="sw" data-sw="${r.k}" ${v ? "checked" : ""} ${dis}></label>`;
      case "seg":
        return `<div class="seg" data-seg="${r.k}">${r.o.map(([ov, l]) => `<button data-v="${ov}" aria-pressed="${String(ov) === String(v)}" ${dis}>${esc(l)}</button>`).join("")}</div>`;
      case "range":
      case "scale": {
        const min = r.type === "scale" ? 0.5 : r.min, max = r.type === "scale" ? 3 : r.max, step = r.type === "scale" ? 0.1 : r.step || 1;
        const f = r.type === "scale" ? fx1 : r.f;
        return `<div class="rg"><input type="range" data-rg="${r.k}" min="${min}" max="${max}" step="${step}" value="${v}" style="--p:${((v - min) / (max - min) * 100).toFixed(1)}%" ${dis}><output>${f(v)}</output></div>`;
      }
      case "fx": {
        const on = !!data[r.on], live = data.pfx_win || data.pfx_fs;
        return `<div class="fxr"><label class="swl"><input type="checkbox" class="sw" data-sw="${r.on}" ${on ? "checked" : ""} ${live ? "" : "disabled"}></label><div class="rg"><input type="range" data-rg="${r.k}" min="0.5" max="2" step="0.01" value="${v}" style="--p:${((v - 0.5) / 1.5 * 100).toFixed(1)}%" ${on && live ? "" : "disabled"}><output>${fx2(v)}</output></div></div>`;
      }
      case "text":
        return `<div class="txr"><input class="inp" data-tx="${r.k}" value="${esc(v || "")}" maxlength="22" spellcheck="false" autocomplete="off"><button class="btn btn-gh sm" data-txs="${r.k}">Zapisz</button></div>`;
      case "dd": {
        const cur = r.o.find(([ov]) => String(ov) === String(v));
        return dd(r.k, cur ? cur[1] : `${v}`, r.o);
      }
      case "mon": {
        const m = (data.monitors || []).find(x => x[0] === v);
        return dd("monitor", m ? m[1] : "-", data.monitors || []);
      }
      case "res": {
        const m = (data.modes || []).find(x => x[0] === data.vmode);
        return dd("vmode", m ? `${m[1]} x ${m[2]}` : "-", (data.modes || []).map(x => [x[0], `${x[1]} x ${x[2]}${x[3] !== 32 ? `, ${x[3]} bit` : ""}`]));
      }
      case "aniso": {
        const opts = [[0, "Wył."]];
        for (let i = 1; i <= (data.anisomax || 0); i++) opts.push([i, `${1 << i}x`]);
        return `<div class="seg" data-seg="aniso">${opts.map(([ov, l]) => `<button data-v="${ov}" aria-pressed="${ov === v}">${l}</button>`).join("")}</div>`;
      }
      case "stream": {
        const min = data.streammin, max = data.streammax;
        return `<div class="rg"><input type="range" data-rg="stream" min="${min}" max="${max}" step="1" value="${v}" style="--p:${((v - min) / Math.max(1, max - min) * 100).toFixed(1)}%"><output>${v} MB</output></div>`;
      }
      case "color": {
        const c = String(v || "0 0 0 255").split(" ").map(Number);
        return `<button class="csw" data-color="${r.k}" style="--c:rgba(${c[0]},${c[1]},${c[2]},${(c[3] / 255).toFixed(3)})" aria-label="Zmień kolor: ${esc(r.t)}"><i></i><span>${Math.round(c[3] / 255 * 100)}%</span></button>`;
      }
    }
    return "";
  }

  function dd(k, label, opts) {
    const open = openDd === k;
    return `<div class="ddw"><button class="dd" data-dd="${k}" aria-expanded="${open}"><span>${esc(label)}</span><svg class="ic"><use href="#i-chev"/></svg></button>${open ? `<div class="ddl">${opts.map(([ov, l]) => `<button data-ddv="${ov}" aria-pressed="${String(ov) === String(k === "vmode" ? data.vmode : data[k])}">${esc(l)}</button>`).join("")}</div>` : ""}</div>`;
  }

  const tip = text => text ? `<span class="tip" data-tip="${esc(text)}">${ic("info")}</span>` : "";

  function rowHtml(r) {
    const dis = r.need && !r.need(data), inline = INLINE.has(r.k) && r.d;
    return `<div class="srow${dis ? " off" : ""}" data-row="${r.k}"><div class="sl"><b>${esc(r.t)}${r.restart ? '<span class="rb">Po restarcie</span>' : ""}${inline || dis ? "" : tip(r.d)}</b>${dis && r.why ? `<small>${esc(r.why)}</small>` : inline ? `<small>${esc(r.d)}</small>` : ""}<small class="serr" data-err="${r.k}" hidden></small></div><div class="sc">${control(r)}</div></div>`;
  }

  function gridItem(r) {
    const dis = r.need && !r.need(data);
    return `<div class="sgi${dis ? " off" : ""}" data-row="${r.k}"><span class="sgl">${esc(r.t)}${r.restart ? '<span class="rb">Po restarcie</span>' : ""}${tip(dis ? r.why : r.d)}</span>${control(r)}</div>`;
  }

  function rowsHtml(rows) {
    let out = "", run = [];
    const flush = () => { out += run.length >= 3 ? `<div class="sgrid">${run.map(gridItem).join("")}</div>` : run.map(rowHtml).join(""); run = []; };
    for (const r of rows) { if (r.type === "sw") run.push(r); else { flush(); out += rowHtml(r); } }
    flush();
    return out;
  }

  function secHtml(sec) {
    return sec.map(x => `<h3>${esc(x.t)}${x.presets ? `<span class="pre">${Object.entries(PRESETS).map(([id, p]) => `<button data-preset="${id}">${p.t}</button>`).join("")}</span>` : ""}</h3>${rowsHtml(x.rows)}`).join("");
  }

  function catHtml(c) {
    const main = c.sec.map(x => ({ ...x, rows: x.rows.filter(r => !MORE.has(r.k)) })).filter(x => x.rows.length);
    const more = c.sec.map(x => ({ t: x.t, rows: x.rows.filter(r => MORE.has(r.k)) })).filter(x => x.rows.length);
    const n = more.reduce((a, x) => a + x.rows.length, 0), open = moreOpen.has(c.id);
    return secHtml(main) + (n ? `<div class="smore"><button class="smore-b" data-morecat="${c.id}" aria-expanded="${open}">${ic("chev")}Więcej opcji<span>${n}</span></button>${open ? `<div class="smore-in">${secHtml(more)}</div>` : ""}</div>` : "");
  }

  function previewHtml() {
    const fonts = ["Tahoma", "Verdana", "Tahoma", "Arial"];
    const col = k => { const c = String(data[k] || "0 0 0 0").split(" ").map(Number); return `rgba(${c[0]},${c[1]},${c[2]},${(c[3] / 255).toFixed(3)})`; };
    const lines = Math.min(6, data.chat_lines || 10), sx = scaleOf(0), sy = scaleOf(1);
    const left = data.chat_h === 0 ? 2 : data.chat_h === 1 ? 50 : 98, top = data.chat_v === 0 ? 4 : data.chat_v === 1 ? 50 : 96;
    const tx = data.chat_h === 0 ? "0" : data.chat_h === 1 ? "-50%" : "-100%", ty = data.chat_v === 0 ? "0" : data.chat_v === 1 ? "-50%" : "-100%";
    const ox = (data.chat_x || 0) * 100, oy = (data.chat_y || 0) * 100;
    const out = data.chat_outline ? "text-shadow:-1px 0 #000,1px 0 #000,0 -1px #000,0 1px #000" : "text-shadow:1px 1px 0 rgba(0,0,0,.85)";
    const msg = Array.from({ length: lines }, (_, i) => `<div>Wiadomość czatu ${i + 1}</div>`).join("");
    return `<div class="cpv"><div class="cpv-s" id="cpvS"><div class="cpv-c" style="left:calc(${left}% + ${ox}%);top:calc(${top}% + ${oy}%);transform:translate(${tx},${ty});width:${(data.chat_width || 1.5) * 26 * sx}%;font-family:${fonts[data.chat_font || 0]},sans-serif;font-weight:${data.chat_font === 2 ? 700 : 400};font-size:${(11 * sy).toFixed(1)}px;text-align:${data.chat_align === 1 ? "right" : "left"}">
      <div class="cpv-b" style="background:${data.chat_bg_hide ? "transparent" : col("chat_color")};color:${col("chat_text_color")};${out}">${msg}</div>
      <div class="cpv-i" style="background:${col("chat_input_color")};color:${col("chat_input_text_color")};${out}">Napisz: wiadomość</div></div></div><small>Podgląd czatu na ekranie gry</small></div>`;
  }

  function filtered() {
    const q = query.trim().toLowerCase();
    if (!q) return null;
    const out = [];
    for (const c of CATS) for (const s of c.sec) for (const r of s.rows) if (`${r.t} ${r.d || ""} ${s.t}`.toLowerCase().includes(q)) out.push({ c, r });
    return out;
  }

  const CTRL_PL = {
    fire: "Strzał", next_weapon: "Następna broń", previous_weapon: "Poprzednia broń", forwards: "Do przodu", backwards: "Do tyłu", left: "W lewo", right: "W prawo",
    zoom_in: "Przybliżenie", zoom_out: "Oddalenie", enter_exit: "Wsiądź i wysiądź", change_camera: "Zmiana kamery", jump: "Skok", sprint: "Sprint", look_behind: "Spójrz za siebie",
    crouch: "Kucnięcie", action: "Akcja", walk: "Chód", vehicle_fire: "Strzał z pojazdu", vehicle_secondary_fire: "Drugi strzał z pojazdu", vehicle_left: "Pojazd w lewo",
    vehicle_right: "Pojazd w prawo", steer_forward: "Pochylenie w przód", steer_back: "Pochylenie w tył", accelerate: "Gaz", brake_reverse: "Hamulec i wsteczny",
    radio_next: "Następna stacja radia", radio_previous: "Poprzednia stacja radia", radio_user_track_skip: "Pomiń utwór użytkownika", horn: "Klakson", sub_mission: "Misja poboczna",
    handbrake: "Hamulec ręczny", vehicle_look_left: "Spójrz w lewo z pojazdu", vehicle_look_right: "Spójrz w prawo z pojazdu", vehicle_look_behind: "Spójrz do tyłu z pojazdu",
    vehicle_mouse_look: "Rozglądanie myszą w pojeździe", special_control_left: "Sterowanie specjalne w lewo", special_control_right: "Sterowanie specjalne w prawo",
    special_control_down: "Sterowanie specjalne w dół", special_control_up: "Sterowanie specjalne w górę", aim_weapon: "Celowanie", conversation_yes: "Rozmowa: tak",
    conversation_no: "Rozmowa: nie", group_control_forwards: "Grupa: naprzód", group_control_back: "Grupa: wstecz"
  };
  const CMD_PL = {
    "enter_passenger|": "Wsiądź jako pasażer", "screenshot|": "Zrzut ekranu", "chatbox|chatboxsay": "Czat", "chatbox|teamsay 255 0 0": "Czat drużynowy", "radar|-1": "Mapa",
    "radar_zoom_in|": "Mapa: przybliż", "radar_zoom_out|": "Mapa: oddal", "radar_move_north|": "Mapa: na północ", "radar_move_south|": "Mapa: na południe",
    "radar_move_east|": "Mapa: na wschód", "radar_move_west|": "Mapa: na zachód", "radar_attach|": "Mapa: wróć do gracza", "radar_opacity_down|": "Mapa: bardziej przezroczysta",
    "radar_opacity_up|": "Mapa: mniej przezroczysta", "radar_help|": "Mapa: pomoc", "voiceptt|1": "Rozmowa głosowa", "chatscrollup|1": "Czat: przewiń w górę",
    "chatscrolldown|-1": "Czat: przewiń w dół", "debugscrollup|1": "Debug: przewiń w górę", "debugscrolldown|-1": "Debug: przewiń w dół"
  };
  const CODE_KEY = {
    Space: "space", Enter: "enter", Tab: "tab", Backspace: "backspace", ShiftLeft: "lshift", ShiftRight: "rshift", ControlLeft: "lctrl", ControlRight: "rctrl", AltLeft: "lalt", AltRight: "ralt",
    ArrowLeft: "arrow_l", ArrowUp: "arrow_u", ArrowRight: "arrow_r", ArrowDown: "arrow_d", Insert: "insert", Delete: "delete", Home: "home", End: "end", PageUp: "pgup", PageDown: "pgdn",
    CapsLock: "capslock", ScrollLock: "scroll", Pause: "pause", NumpadMultiply: "num_mul", NumpadAdd: "num_add", NumpadSubtract: "num_sub", NumpadDecimal: "num_dec", NumpadDivide: "num_div",
    NumpadEnter: "num_enter", Semicolon: ";", Equal: "=", Comma: ",", Minus: "-", Period: ".", Slash: "/", Quote: "'", BracketLeft: "[", Backslash: "\\", BracketRight: "]"
  };
  const KEY_PL = {
    mouse1: "LPM", mouse2: "PPM", mouse3: "ŚPM", mouse4: "MYSZ 4", mouse5: "MYSZ 5", mouse_wheel_up: "KÓŁKO W GÓRĘ", mouse_wheel_down: "KÓŁKO W DÓŁ",
    lshift: "L SHIFT", rshift: "P SHIFT", lctrl: "L CTRL", rctrl: "P CTRL", lalt: "L ALT", ralt: "P ALT", space: "SPACJA", backspace: "BACKSPACE",
    arrow_l: "STRZAŁKA W LEWO", arrow_u: "STRZAŁKA W GÓRĘ", arrow_r: "STRZAŁKA W PRAWO", arrow_d: "STRZAŁKA W DÓŁ", pgup: "PAGE UP", pgdn: "PAGE DOWN",
    num_mul: "NUM *", num_add: "NUM +", num_sub: "NUM -", num_dec: "NUM ,", num_div: "NUM /", num_enter: "NUM ENTER", capslock: "CAPS LOCK", scroll: "SCROLL LOCK"
  };
  let binds = null, capture = null, bindsAsked = false, resetAsk = 0;

  const keyLabel = k => !k ? "-" : KEY_PL[k] || (/^num_\d$/.test(k) ? `NUM ${k.slice(4)}` : k.toUpperCase());
  const codeKey = code => {
    if (/^Key[A-Z]$/.test(code)) return code.slice(3).toLowerCase();
    if (/^Digit\d$/.test(code)) return code.slice(5);
    if (/^F([1-9]|1[0-2])$/.test(code)) return code;
    if (/^Numpad\d$/.test(code)) return `num_${code.slice(6)}`;
    return CODE_KEY[code] || "";
  };
  const VK_KEY = {
    8: "backspace", 9: "tab", 19: "pause", 20: "capslock", 32: "space", 33: "pgup", 34: "pgdn", 35: "end", 36: "home", 37: "arrow_l", 38: "arrow_u", 39: "arrow_r", 40: "arrow_d",
    45: "insert", 46: "delete", 106: "num_mul", 107: "num_add", 109: "num_sub", 110: "num_dec", 111: "num_div", 145: "scroll",
    186: ";", 187: "=", 188: ",", 189: "-", 190: ".", 191: "/", 219: "[", 220: "\\", 221: "]", 222: "'"
  };
  const eventKey = e => {
    const byCode = codeKey(e.code || "");
    if (byCode) return byCode;
    const c = e.keyCode || e.which || 0;
    if (c >= 65 && c <= 90) return String.fromCharCode(c + 32);
    if (c >= 48 && c <= 57) return String.fromCharCode(c);
    if (c >= 112 && c <= 123) return `F${c - 111}`;
    if (c >= 96 && c <= 105) return `num_${c - 96}`;
    if (c === 13) return e.location === 3 ? "num_enter" : "enter";
    if (c === 16) return e.location === 2 ? "rshift" : "lshift";
    if (c === 17) return e.location === 2 ? "rctrl" : "lctrl";
    if (c === 18) return e.location === 2 ? "ralt" : "lalt";
    if (VK_KEY[c]) return VK_KEY[c];
    const ch = String(e.key || "");
    return /^[a-z0-9]$/i.test(ch) ? ch.toLowerCase() : "";
  };

  let bindDups = {};
  function findDups() {
    bindDups = {};
    if (!binds) return;
    const uses = {};
    const add = (key, ctx, label, id) => { if (!key) return; (uses[key] = uses[key] || []).push({ ctx, label, id }); };
    for (const c of binds.controls) for (const k of c.k) add(k, c.t, CTRL_PL[c.c] || c.c, `control|${c.c}`);
    for (const c of binds.commands) if (!c.res) add(c.k, 3, CMD_PL[`${c.cmd}|${c.args}`] || `${c.cmd}${c.args ? " " + c.args : ""}`, `command|${c.id}`);
    for (const [key, list] of Object.entries(uses)) {
      const clash = (a, b) => a.id !== b.id && (a.ctx === b.ctx || a.ctx === 2 || b.ctx === 2 || a.ctx === 3 && b.ctx === 3);
      const byId = {};
      for (const a of list) for (const b of list) if (clash(a, b)) (byId[a.id] = byId[a.id] || new Set()).add(b.label);
      if (Object.keys(byId).length) bindDups[key] = byId;
    }
  }

  function keyBtn(kind, name, slot, key) {
    const on = capture && capture.kind === kind && capture.name === name && capture.slot === slot;
    const dup = key && bindDups[key] && bindDups[key][`${kind}|${name}`];
    const tip = dup ? `Ten klawisz ma też: ${[...dup].join(", ")}. Kliknij i naciśnij nowy klawisz. PPM czyści.` : "Kliknij i naciśnij nowy klawisz. PPM czyści.";
    return `<button class="kb${on ? " cap" : ""}${key ? "" : " none"}${dup && !on ? " dup" : ""}" data-bk="${kind}" data-bn="${esc(name)}" data-bs="${slot}" title="${esc(tip)}">${on ? "Naciśnij klawisz" : esc(keyLabel(key))}</button>`;
  }

  function bindsHtml() {
    findDups();
    if (!binds) { if (!bindsAsked) { bindsAsked = true; api.send("binds_get"); } return `<p class="sload"><span class="spin"></span>Wczytuję bindy.</p>`; }
    const grp = t => binds.controls.filter(c => c.t === t).map(c => `<div class="srow kbrow"><div class="sl"><b>${esc(CTRL_PL[c.c] || c.c)}</b></div><div class="kbs">${keyBtn("control", c.c, 0, c.k[0])}${keyBtn("control", c.c, 1, c.k[1])}</div></div>`).join("");
    const cmdRow = c => `<div class="srow kbrow"><div class="sl"><b>${esc(CMD_PL[`${c.cmd}|${c.args}`] || `${c.cmd}${c.args ? " " + c.args : ""}`)}</b>${c.res ? `<small>${esc(c.res)}</small>` : ""}</div><div class="kbs">${keyBtn("command", c.id, 0, c.k)}</div></div>`;
    const mta = binds.commands.filter(c => !c.res), srv = binds.commands.filter(c => c.res);
    const dupN = Object.keys(bindDups).length;
    return `<p class="khint">Kliknij klawisz, a potem naciśnij nowy klawisz albo przycisk myszy. ESC anuluje, PPM na klawiszu czyści przypisanie.</p>
      ${dupN ? `<p class="khint kdup">${dupN === 1 ? "Jeden klawisz ma" : `${dupN} ${dupN % 10 >= 2 && dupN % 10 <= 4 && (dupN % 100 < 12 || dupN % 100 > 14) ? "klawisze mają" : "klawiszy ma"}`} naraz kilka akcji w tej samej sytuacji. Są zaznaczone, a po najechaniu widać, z czym się gryzą.</p>` : ""}
      <h3>Pieszo</h3>${grp(0)}<h3>Pojazd</h3>${grp(1)}<h3>Pieszo i w pojeździe</h3>${grp(2)}
      ${mta.length ? `<h3>Komendy MTA</h3>${mta.map(cmdRow).join("")}` : ""}
      ${srv.length ? `<h3>Komendy serwera</h3>${srv.map(cmdRow).join("")}` : ""}
      <div class="kfoot"><button class="btn btn-gh sm" data-breset>${resetAsk > Date.now() ? "Na pewno? Kliknij jeszcze raz" : "Przywróć domyślne"}</button></div>`;
  }

  function benchHtml() {
    const b = bench, runs = b && Array.isArray(b.runs) ? b.runs : [];
    const busy = b && b.running, can = b && b.connected && !busy;
    const why = !b ? "Wczytuję wyniki." : busy ? "Pomiar trwa. Wróć do gry i stój w miejscu." : !b.connected ? "Wejdź na serwer, żeby zmierzyć grę." : "Menu się zamknie, a gra przez 10 sekund zmierzy, ile czasu zabiera każda część klatki. Stój w miejscu i nie ruszaj kamerą.";
    let h = `<h3>Pomiar klatki</h3><div class="srow"><div class="sl"><b>Zmierz 10 sekund gry</b><small>${why}</small></div><div class="sc"><button class="btn btn-acc sm" data-bench ${can ? "" : "disabled"} ${busy || benchAsk ? 'aria-busy="true"' : ""}>${busy || benchAsk ? '<span class="spin"></span>Mierzę' : "Zmierz"}</button></div></div>`;
    if (!runs.length) return h + `<div class="sempty"><b>Brak pomiarów</b>Wynik pojawi się tutaj po pierwszym pomiarze.</div>`;
    const r = runs[Math.min(benchSel, runs.length - 1)], ms = Math.max(0.001, r.ms);
    const parts = (r.parts || []).filter(p => p.ms >= 0.005 || p.k === "gta").sort((a, c) => c.ms - a.ms);
    const bar = v => `<span class="bn-bar"><i style="width:${Math.min(100, v / ms * 100).toFixed(1)}%"></i></span>`;
    h += `<h3>Wynik z ${esc(r.when.slice(11, 16))}, ${esc(r.when.slice(8, 10))}.${esc(r.when.slice(5, 7))}</h3>
      <p class="bn-sum">Średnio <b>${fx1(r.fps)} FPS</b> (${fx2(r.ms)} ms na klatkę), 1% najgorszych klatek <b>${fx1(r.low)} FPS</b>, najgorsza klatka <b>${fx1(r.worst)} ms</b>, przycięć ${r.spikes}.</p>
      <div class="bn-head"><span>Część klatki</span><span></span><span>ms na klatkę</span><span>udział</span><span>w najgorszej</span></div>
      ${parts.map(p => `<div class="bn-row"><span>${esc(PART_T[p.k] || p.k)}</span>${bar(p.ms)}<span>${fx2(p.ms)}</span><span>${Math.round(p.ms / ms * 100)}%</span><span>${fx1(p.w)}</span></div>`).join("")}
      <p class="bn-note">Części GTA mogą zawierać pracę MTA wykonywaną w środku gry, na przykład synchronizację pojazdów. GTA: pozostałe to czas, którego silnik nie przypisał do żadnej części, w tym skrypty uruchamiane spoza eventów i timerów, na przykład klawisze i komendy.</p>`;
    const g = r.d3d;
    if (g && Array.isArray(g.parts)) {
      h += `<h3>Wywołania karty graficznej</h3>
        <p class="bn-sum">W wywołaniach karty (D3D i DXVK) gra spędza <b>${fx2(g.ms)} ms</b> na klatkę: ${g.calls} wywołań, w tym ${g.draws} rysowań. Obiekty z shaderami MTA zajmują ${fx2(g.shms)} ms i ${g.shd} rysowań.</p>
        <div class="bn-head"><span>Część klatki</span><span></span><span>ms w karcie</span><span>rysowań</span><span>z czasu części</span></div>
        ${g.parts.map(p => `<div class="bn-row"><span>${esc(PART_T[p.k] || p.k)}</span>${bar(p.ms)}<span>${fx2(p.ms)}</span><span>${p.d}</span><span>${p.of > 0 ? Math.min(100, Math.round(p.ms / p.of * 100)) : 0}%</span></div>`).join("")}
        <p class="bn-note">Czas w karcie to praca procesora przy przekazywaniu poleceń do karty, a nie praca samej karty. Rysowanie dx i GUI z MTA nie jest tu liczone. Sam pomiar dodaje do wyniku około ${fx2(g.ovh)} ms na klatkę.</p>`;
    }
    const res = r.res || [];
    if (res.length) {
      const top = Math.max(0.001, res[0].ms);
      h += `<h3>Skrypty Lua według zasobów</h3><div class="bn-head bn-res"><span>Zasób</span><span></span><span>ms na klatkę</span><span>render</span><span>eventy</span><span>timery</span><span>pamięć</span></div>
        ${res.map(x => `<div class="bn-row bn-res"><span class="bn-n">${esc(x.n)}</span><span class="bn-bar"><i style="width:${Math.min(100, x.ms / top * 100).toFixed(1)}%"></i></span><span>${fx2(x.ms)}</span><span>${fx2(x.r)}</span><span>${fx2(x.e)}</span><span>${fx2(x.t)}</span><span>${fx2(x.gc)}</span></div>`).join("")}`;
    }
    if (runs.length > 1) {
      h += `<h3>Poprzednie pomiary</h3>${runs.map((x, i) => `<button class="bn-run" data-run="${i}" ${i === Math.min(benchSel, runs.length - 1) ? 'aria-current="true"' : ""}><span>${esc(x.when.slice(11, 19))}</span><span>${fx1(x.fps)} FPS</span><span>${fx2(x.ms)} ms</span><span>najgorsze 1%: ${fx1(x.low)} FPS</span></button>`).join("")}`;
    }
    return h;
  }

  function aboutHtml() {
    const row = (t, d) => `<div class="srow"><div class="sl"><b>${t}</b><small>${d}</small></div></div>`;
    return `<h3>CM Turbo</h3>
      ${row("Zmieniona wersja Multi Theft Auto: San Andreas", "Powstaje na podstawie MTA 1.6. Nie jest powiązana z zespołem Multi Theft Auto, Rockstar Games ani Take-Two Interactive.")}
      ${row("Autorzy", "MTA: (C) 2003-2026 Multi Theft Auto i współtwórcy. Grand Theft Auto i znaki towarowe należą do ich właścicieli.")}
      <h3>Licencja</h3>
      ${row("GNU GPL w wersji 3", "Możesz kopiować, zmieniać i rozpowszechniać ten program na warunkach licencji. Jej treść jest w pliku MTA\\licenses\\GPL-3.0.txt.")}
      ${row("Bez gwarancji", "Program jest rozpowszechniany bez żadnej gwarancji, także bez gwarancji przydatności do konkretnego celu.")}
      ${row("Kod źródłowy", "Informacja o kodzie tej wersji jest w pliku MTA\\licenses\\CM-TURBO.txt.")}
      <h3>Składniki innych autorów</h3>
      ${row("Biblioteki", "Licencje bibliotek są w folderze MTA\\licenses, a licencje dodatków w pliku MTA\\addons\\ZRODLA.txt.")}
      ${row("Skalowanie świata", "Używa AMD FidelityFX Super Resolution 1, licencja MIT.")}
      ${row("Dźwięk", "BASS, autor: Un4seen Developments.")}`;
  }

  function stopCapture() {
    window.removeEventListener("keydown", capKey, true);
    window.removeEventListener("mousedown", capMouse, true);
    window.removeEventListener("wheel", capWheel, true);
    window.removeEventListener("contextmenu", capCtx, true);
  }

  function applyBind(key) {
    const c = capture;
    capture = null;
    stopCapture();
    if (!c) return;
    api.send("bind", [c.kind, c.slot, key, c.name].join("\n"));
    rerenderBinds();
  }

  function cancelCapture() { capture = null; stopCapture(); rerenderBinds(); }

  function capKey(e) {
    e.preventDefault(); e.stopImmediatePropagation();
    if (e.code === "Escape" || e.key === "Escape" || e.keyCode === 27) { cancelCapture(); return; }
    if (e.repeat) return;
    const k = eventKey(e);
    if (!k) { note("Tego klawisza nie da się przypisać.", true); return; }
    applyBind(k);
  }
  function capMouse(e) {
    e.preventDefault(); e.stopImmediatePropagation();
    if (!capture || performance.now() - capture.at < 250) return;
    swallowMouse();
    applyBind(["mouse1", "mouse3", "mouse2", "mouse4", "mouse5"][e.button] || "mouse1");
  }
  function swallowMouse() {
    const kinds = ["click", "auxclick", "contextmenu"];
    const kill = e => { e.preventDefault(); e.stopImmediatePropagation(); };
    const end = () => {
      window.removeEventListener("mouseup", end, true);
      setTimeout(() => kinds.forEach(k => window.removeEventListener(k, kill, true)), 120);
    };
    kinds.forEach(k => window.addEventListener(k, kill, true));
    window.addEventListener("mouseup", end, true);
  }
  function capWheel(e) { e.preventDefault(); e.stopImmediatePropagation(); applyBind(e.deltaY < 0 ? "mouse_wheel_up" : "mouse_wheel_down"); }
  function capCtx(e) { e.preventDefault(); e.stopImmediatePropagation(); }

  function startCapture(kind, name, slot) {
    stopCapture();
    capture = { kind, name, slot, at: performance.now() };
    rerenderBinds();
    setTimeout(() => {
      if (!capture) return;
      window.addEventListener("keydown", capKey, true);
      window.addEventListener("mousedown", capMouse, true);
      window.addEventListener("wheel", capWheel, { capture: true, passive: false });
      window.addEventListener("contextmenu", capCtx, true);
    }, 0);
  }

  function rerenderBinds() {
    if (cat !== "binds" || query) return;
    const box = root && root.querySelector("#setBox");
    const top = box ? box.scrollTop : 0;
    render();
    const nb = root && root.querySelector("#setBox");
    if (nb) nb.scrollTop = top;
  }

  function bindsClick(b, e) {
    const d = b.dataset;
    if (d.bk) { startCapture(d.bk, d.bn, Number(d.bs)); return true; }
    if (d.breset !== undefined) {
      if (resetAsk > Date.now()) { resetAsk = 0; api.send("bind", ["default", 0, "", ""].join("\n")); }
      else { resetAsk = Date.now() + 4000; setTimeout(rerenderBinds, 4100); }
      rerenderBinds();
      return true;
    }
    return false;
  }

  function bindsContext(e) {
    const b = e.target.closest("[data-bk]");
    if (!b || capture) return;
    e.preventDefault();
    api.send("bind", [b.dataset.bk, b.dataset.bs, "", b.dataset.bn].join("\n"));
  }

  function render() {
    if (!root) return;
    if (!data) { root.innerHTML = `<div class="set"><div class="sh"><h2>Ustawienia</h2></div><p class="sload"><span class="spin"></span>Wczytuję ustawienia gry.</p></div>`; return; }
    const res = filtered(), c = CATS.find(x => x.id === cat) || CATS[0];
    const nav = CATS.map(x => `<button class="snav" data-cat="${x.id}" ${!res && x.id === c.id ? 'aria-current="true"' : ""}>${ic(x.ic)}${esc(x.t)}</button>`).join("");
    let body;
    if (res) body = res.length ? `<h3>Wyniki wyszukiwania</h3>${res.map(({ c: rc, r }) => rowHtml(r).replace('<div class="sl">', `<div class="sl"><em>${esc(rc.t)}</em>`)).join("")}` : `<div class="sempty"><b>Nic nie znaleziono</b>Spróbuj innego słowa.</div>`;
    else body = c.id === "binds" ? bindsHtml() : c.id === "about" ? aboutHtml() : c.id === "bench" ? benchHtml() : catHtml(c);
    if (!res && c.preview) body = `<div class="schat"><div>${body}</div><aside class="cpv-side">${previewHtml()}</aside></div>`;
    root.innerHTML = `<div class="set">
      <div class="sh"><h2>Ustawienia</h2><span class="snote" id="setNote"></span><label class="search">${ic("search")}<input id="setQ" type="search" placeholder="Szukaj ustawienia" value="${esc(query)}" autocomplete="off" spellcheck="false" aria-label="Szukaj ustawienia"></label></div>
      <div class="sbody"><nav class="snavs">${nav}</nav><div class="sbox${res ? " sres" : ""}" id="setBox">${body}</div></div>
      ${data.restart ? `<div class="sbar"><span>Część zmian zadziała po ponownym uruchomieniu gry.${data.connected ? " Gra sama wróci na ten serwer." : ""}</span><button class="btn btn-acc sm" data-restart>${data.connected ? "Uruchom ponownie i wróć" : "Uruchom ponownie"}</button></div>` : ""}
    </div>`;
    const q = root.querySelector("#setQ");
    q.addEventListener("input", e => {
      clearTimeout(q._t);
      const v = e.target.value;
      q._t = setTimeout(() => { query = v; render(); const n = root.querySelector("#setQ"); n.focus(); n.setSelectionRange(v.length, v.length); }, 120);
    });
  }

  function note(t, err) {
    const n = root && root.querySelector("#setNote");
    if (!n) return;
    n.textContent = t;
    n.classList.toggle("err", !!err);
    clearTimeout(noteT);
    noteT = setTimeout(() => { n.textContent = ""; }, 1600);
  }

  function send(k, v) {
    if (k === "vmode" || k === "dispmode") { api.send("set", `video=${k === "vmode" ? v : data.vmode} ${k === "dispmode" ? v : data.dispmode}`); return; }
    if (k === "chat_sx" || k === "chat_sy") {
      const sx = k === "chat_sx" ? v : scaleOf(0), sy = k === "chat_sy" ? v : scaleOf(1);
      data.chat_scale = `${Number(sx).toFixed(2)} ${Number(sy).toFixed(2)}`;
      api.send("set", `chat_scale=${data.chat_scale}`);
      return;
    }
    api.send("set", `${k}=${v}`);
  }

  function throttled(k, v) {
    const p = pending.get(k) || {};
    p.v = v;
    if (!p.t) {
      send(k, v);
      p.t = setTimeout(() => { const q = pending.get(k); pending.delete(k); if (q && q.v !== v) send(k, q.v); }, 120);
    }
    pending.set(k, p);
  }

  function setLocal(k, v) {
    if (k === "vmode") data.vmode = Number(v);
    else if (k !== "chat_sx" && k !== "chat_sy") data[k] = v;
    if (cat === "chat" && !query) { const pv = root.querySelector(".cpv"); if (pv) pv.outerHTML = previewHtml(); }
  }

  function refreshDeps() {
    if (!root) return;
    for (const [k, r] of ROWS) {
      if (!r.need && r.type !== "fx") continue;
      const el = root.querySelector(`[data-row="${k}"]`);
      if (!el) continue;
      const want = rowHtml(r);
      if (el.classList.contains("sgi")) { const w2 = gridItem(r); if (el._h !== w2 && !el.contains(document.activeElement)) { el.outerHTML = w2; const n2 = root.querySelector(`[data-row="${k}"]`); if (n2) n2._h = w2; } continue; }
      if (el._h !== want && !el.contains(document.activeElement)) { el.outerHTML = want; const n = root.querySelector(`[data-row="${k}"]`); if (n) n._h = want; }
    }
  }

  function colorPop(btn) {
    closeColor();
    const k = btn.dataset.color, r = ROWS.get(k), c = String(data[k] || "0 0 0 255").split(" ").map(Number);
    const pop = document.createElement("div");
    pop.className = "cpop";
    pop.dataset.for = k;
    pop.innerHTML = `<div class="cpop-g">${SWATCH.map(s => `<button data-sw-c="${s}" style="background:rgb(${s.split(" ").join(",")})" aria-label="Kolor"></button>`).join("")}</div>
      <label class="cpop-a">Krycie<div class="rg"><input type="range" data-ca="${k}" min="${r.min || 0}" max="255" step="1" value="${c[3]}" style="--p:${((c[3] - (r.min || 0)) / (255 - (r.min || 0)) * 100).toFixed(1)}%"><output>${Math.round(c[3] / 255 * 100)}%</output></div></label>`;
    btn.closest(".sc").appendChild(pop);
  }

  function closeColor() { const p = root && root.querySelector(".cpop"); if (p) p.remove(); }

  function applyColor(k, rgb, a) {
    const r = ROWS.get(k), alpha = Math.max(r.min || 0, a);
    data[k] = `${rgb} ${alpha}`;
    const b = root.querySelector(`[data-color="${k}"]`);
    if (b) { const c = data[k].split(" ").map(Number); b.style.setProperty("--c", `rgba(${c[0]},${c[1]},${c[2]},${(c[3] / 255).toFixed(3)})`); b.querySelector("span").textContent = `${Math.round(c[3] / 255 * 100)}%`; }
    if (cat === "chat") { const pv = root.querySelector(".cpv"); if (pv) pv.outerHTML = previewHtml(); }
    throttled(k, data[k]);
  }

  function onClick(e) {
    const t = e.target;
    if (!t.closest(".cpop") && !t.closest("[data-color]")) closeColor();
    const b = t.closest("button");
    if (!b || b.disabled || !root.contains(b)) { if (openDd && !t.closest(".ddw")) { openDd = ""; render(); } return; }
    const d = b.dataset;
    if (bindsClick(b, e)) return;
    if (d.morecat) {
      if (moreOpen.has(d.morecat)) moreOpen.delete(d.morecat); else moreOpen.add(d.morecat);
      const top = root.querySelector("#setBox").scrollTop;
      render();
      const nb = root.querySelector("#setBox");
      nb.scrollTop = top;
      const m = nb.querySelector(".smore-in");
      if (m) m.classList.add("in");
      return;
    }
    if (d.cat) { if (cat === d.cat && !query) return; cat = d.cat; query = ""; openDd = ""; render(); root.querySelector("#setBox").scrollTop = 0; if (cat === "bench") api.send("bench_get"); return; }
    if (d.bench !== undefined) { benchAsk = true; render(); api.send("bench_start"); return; }
    if (d.run !== undefined) { const i = Number(d.run); if (i === benchSel) return; benchSel = i; render(); return; }
    if (d.restart !== undefined) { b.disabled = true; b.innerHTML = '<span class="spin"></span>Uruchamiam ponownie'; api.send("restart"); return; }
    if (d.preset) { const p = PRESETS[d.preset]; for (const [k, v] of Object.entries(p.v)) { const val = k === "aniso" ? Math.min(v, data.anisomax || 0) : v; data[k] = val; send(k, val); } render(); note(`Ustawiono profil: ${p.t}`); return; }
    if (d.dd) { openDd = openDd === d.dd ? "" : d.dd; render(); return; }
    if (d.ddv !== undefined) { const k = openDd; openDd = ""; const v = k === "vmode" ? Number(d.ddv) : Number(d.ddv); setLocal(k, v); send(k, v); render(); return; }
    if (d.color) { root.querySelector(`.cpop[data-for="${d.color}"]`) ? closeColor() : colorPop(b); return; }
    if (d.swC) { const pop = b.closest(".cpop"), k = pop.dataset.for, a = Number(pop.querySelector("[data-ca]").value); applyColor(k, d.swC, a); return; }
    if (d.txs) { const inp = root.querySelector(`[data-tx="${d.txs}"]`); if (inp) { b.disabled = true; send(d.txs, inp.value.trim()); } return; }
    const seg = b.closest("[data-seg]");
    if (seg && d.v !== undefined) {
      if (b.getAttribute("aria-pressed") === "true") return;
      const k = seg.dataset.seg, raw = d.v, v = raw === "true" ? true : raw === "false" ? false : Number(raw);
      for (const x of seg.querySelectorAll("button")) x.setAttribute("aria-pressed", String(x === b));
      setLocal(k, v);
      send(k, typeof v === "boolean" ? (v ? 1 : 0) : v);
      refreshDeps();
    }
  }

  function onChange(e) {
    const t = e.target;
    if (t.dataset.sw) { setLocal(t.dataset.sw, t.checked); send(t.dataset.sw, t.checked ? 1 : 0); refreshDeps(); }
  }

  function onInput(e) {
    const t = e.target;
    if (t.dataset.rg) {
      const k = t.dataset.rg, r = ROWS.get(k) || {}, v = Number(t.value), min = Number(t.min), max = Number(t.max);
      t.style.setProperty("--p", `${((v - min) / (max - min) * 100).toFixed(1)}%`);
      const o = t.parentNode.querySelector("output");
      if (o) o.textContent = r.type === "fx" ? fx2(v) : r.type === "scale" ? fx1(v) : k === "stream" ? `${v} MB` : r.f ? r.f(v) : v;
      setLocal(k, v);
      throttled(k, v);
    } else if (t.dataset.ca) {
      const k = t.dataset.ca, v = Number(t.value), min = Number(t.min);
      t.style.setProperty("--p", `${((v - min) / (255 - min) * 100).toFixed(1)}%`);
      t.parentNode.querySelector("output").textContent = `${Math.round(v / 255 * 100)}%`;
      const c = String(data[k]).split(" ");
      applyColor(k, c.slice(0, 3).join(" "), v);
    }
  }

  function onKey(e) {
    if (e.key === "Enter" && e.target.dataset && e.target.dataset.tx) { e.preventDefault(); const b = root.querySelector(`[data-txs="${e.target.dataset.tx}"]`); if (b) b.click(); }
  }

  return {
    init(a) { api = a; },
    mount(el) {
      if (root !== el) {
        root = el;
        el.addEventListener("click", onClick);
        el.addEventListener("change", onChange);
        el.addEventListener("input", onInput);
        el.addEventListener("keydown", onKey);
        el.addEventListener("contextmenu", bindsContext);
      }
      render();
      api.send("set_get");
      if (cat === "bench") api.send("bench_get");
    },
    bench(d) {
      if (!d || typeof d !== "object") return;
      const before = bench && Array.isArray(bench.runs) && bench.runs.length ? bench.runs[0].when : "";
      bench = d;
      benchAsk = false;
      if (Array.isArray(d.runs) && d.runs.length && d.runs[0].when !== before) benchSel = 0;
      if (root && cat === "bench" && !query) render();
    },
    side(n) {
      if (capture && (n === 4 || n === 5)) applyBind(`mouse${n}`);
    },
    binds(j, ok, err) {
      if (j && typeof j === "object") binds = j;
      const lost = ok && err ? String(err).split(",").map(c => CTRL_PL[c] || c).join(", ") : "";
      if (ok) note(lost ? `Zapisano. Ten klawisz miała też akcja: ${lost}. Sprawdź jej klawisz.` : "Zapisano"); else note(err || "Nie zapisano", true);
      if (!bindsAsked) return;
      rerenderBinds();
    },
    data(d) {
      if (!d || typeof d !== "object") return;
      const first = !data;
      data = d;
      if (first || !root.contains(document.activeElement) || document.activeElement === document.body) render();
    },
    result(k, ok, err, d) {
      if (d && typeof d === "object") {
        const restartChanged = !data || data.restart !== d.restart;
        data = d;
        if (restartChanged) render();
      }
      const e = root && root.querySelector(`[data-err="${k}"]`);
      if (!ok) {
        if (e) { e.textContent = err || "Nie udało się zapisać tej wartości."; e.hidden = false; }
        note("Nie zapisano", true);
        refreshDeps();
      } else {
        if (e) e.hidden = true;
        if (k === "nick" && root) { const b = root.querySelector('[data-txs="nick"]'); if (b) b.disabled = false; }
        note("Zapisano");
      }
      if (!ok && k === "nick" && root) { const b = root.querySelector('[data-txs="nick"]'); if (b) b.disabled = false; }
    }
  };
})();
