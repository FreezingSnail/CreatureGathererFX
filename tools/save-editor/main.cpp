#include "Editor.hpp"
int gui(bool smoke) {
    if (!SDL_Init(SDL_INIT_VIDEO))
        throw runtime_error(SDL_GetError());
    SDL_Window *w = nullptr;
    SDL_Renderer *r = nullptr;
    if (!SDL_CreateWindowAndRenderer("Open Bay Save Editor", 1090, 770, SDL_WINDOW_RESIZABLE | (smoke ? SDL_WINDOW_HIDDEN : 0), &w, &r))
        throw runtime_error(SDL_GetError());
    SDL_SetWindowMinimumSize(w, 890, 650);
    SDL_SetRenderVSync(r, 1);
    IMGUI_CHECKVERSION();
    CreateContext();
    auto &io = GetIO();
    io.IniFilename = nullptr;
    io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;
    const char *font = "/System/Library/Fonts/Supplemental/Arial.ttf";
    if (fs::exists(font))
        io.Fonts->AddFontFromFileTTF(font, 17);
    StyleColorsDark();
    auto &style = GetStyle();
    style.FramePadding = {9, 6};
    style.ItemSpacing = {9, 8};
    style.FrameRounding = 6;
    style.WindowPadding = {16, 16};
    style.Colors[ImGuiCol_WindowBg] = {.05f, .1f, .14f, 1};
    style.Colors[ImGuiCol_Button] = {.08f, .35f, .34f, 1};
    style.Colors[ImGuiCol_Header] = {.1f, .38f, .38f, 1};
    ImGui_ImplSDL3_InitForSDLRenderer(w, r);
    ImGui_ImplSDLRenderer3_Init(r);
    Editor app;
    app.refresh();
    if (smoke) {
        app.openFile("build/playtest-saves/region_starter.bin");
        check(app.loaded, app.message);
    }
    bool running = true;
    int frame = 0;
    while (running) {
        SDL_Event e;
        while (SDL_PollEvent(&e)) {
            ImGui_ImplSDL3_ProcessEvent(&e);
            if (e.type == SDL_EVENT_QUIT || e.type == SDL_EVENT_WINDOW_CLOSE_REQUESTED) {
                if (app.loaded && !(app.current == app.doc.base)) {
                    SDL_MessageBoxButtonData buttons[] = {{SDL_MESSAGEBOX_BUTTON_ESCAPEKEY_DEFAULT, 0, "Keep editing"}, {0, 1, "Discard"}};
                    SDL_MessageBoxData question{SDL_MESSAGEBOX_WARNING, w, "Unsaved edits", "Discard changes and close?", 2, buttons, nullptr};
                    int choice = 0;
                    if (SDL_ShowMessageBox(&question, &choice) && choice == 1)
                        running = false;
                } else
                    running = false;
            }
            if (e.type == SDL_EVENT_DROP_FILE && e.drop.data)
                app.openFile(e.drop.data);
        }
        if (smoke) {
            app.page = frame % 11;
            app.editing = frame >= 11;
            if (++frame == 22)
                running = false;
        }
        ImGui_ImplSDLRenderer3_NewFrame();
        ImGui_ImplSDL3_NewFrame();
        NewFrame();
        app.frame();
        Render();
        SDL_RenderClear(r);
        ImGui_ImplSDLRenderer3_RenderDrawData(GetDrawData(), r);
        if (smoke && frame == 13 && getenv("CG_EDITOR_PREVIEW")) {
            auto *surface = SDL_RenderReadPixels(r, nullptr);
            if (surface) {
                SDL_SaveBMP(surface, getenv("CG_EDITOR_PREVIEW"));
                SDL_DestroySurface(surface);
            }
        }
        SDL_RenderPresent(r);
        if (!smoke)
            SDL_Delay(12);
    }
    ImGui_ImplSDLRenderer3_Shutdown();
    ImGui_ImplSDL3_Shutdown();
    DestroyContext();
    SDL_DestroyRenderer(r);
    SDL_DestroyWindow(w);
    SDL_Quit();
    return 0;
}

void tests() {
    exportsDir = fs::path("build/editor/tests") / to_string(random_device{}());
    check(fs::create_directories(exportsDir), "Test directory already exists");
    int n = 0;
    for (auto &file : fs::directory_iterator("build/playtest-saves")) {
        if (file.path().extension() != ".bin")
            continue;
        auto d = Document::open(file.path());
        auto s = d.base;
        check(d.encoded(s, false) == bytes(file.path()), "No-op changed bytes");
        s.s.coins ^= 1;
        s.s.flags[0] ^= 1;
        s.s.flags[29] ^= 0x80;
        s.s.lastHealer = 19 | (98 << 8);
        auto raw = d.render(s);
        auto roundTrip = readState(raw);
        check(roundTrip.s.flags[29] == s.s.flags[29] && roundTrip.s.lastHealer == s.s.lastHealer,
              "Discovery bit or healer lost on editor round trip");
        d.container = repack("", d.image);
        check(unpack(d.encoded(s, true)) == raw, "Container mismatch");
        for (int i = 0; i < STORE_CAPACITY; i++)
            s.create(i, i % 128, 10);
        s.assign(0, 100);
        s.health(100, 0);
        s.health(0, 5);
        d.render(s);
        s.slots[23] = {};
        s.slots[23].id = 255;
        d.render(s);
        auto invalid = s;
        invalid.s.partySlots[1] = invalid.s.partySlots[0];
        bool rejected = false;
        try {
            d.render(invalid);
        } catch (runtime_error &) {
            rejected = true;
        }
        check(rejected, "Duplicate party accepted");
        n++;
    }
    bool invalidContainer = false;
    try {
        unpack("bad");
    } catch (runtime_error &) {
        invalidContainer = true;
    }
    check(invalidContainer, "Bad container accepted");
    check(n == 19, "Generate 19 checkpoints with make playtest-saves");
    check(catalog.chests.size() == 35 && catalog.trainers.size() == 115 && catalog.quests.size() == 56, "Catalog changed. Verify progress mappings.");
    SaveImage blank;
    blank.fill(255);
    bool rejected = false;
    try {
        readState(blank);
    } catch (runtime_error &) {
        rejected = true;
    }
    check(rejected, "Blank save accepted");
    auto source = Document::open("build/playtest-saves/region_starter.bin");
    auto a = source.base;
    a.assign(1, a.s.partySlots[0]);
    a.s.lures[lureSlot(2)] = 99;
    a.health(a.s.partySlots[0], 0);
    source.render(a);
    check(!diff(source.base, a).empty(), "Missing comparison");
    auto p = exportCopy(source, a, false);
    check(Document::open(p).base == a, "Disk export");
    bool refused = false;
    try {
        exclusive(p, "bad");
    } catch (runtime_error &) {
        refused = true;
    }
    check(refused && Document::open(p).base == a, "Existing file overwritten");
    source.container = repack("", source.image);
    auto c = exportCopy(source, a, true);
    check(Document::open(c).base == a, "Ardens disk export");
    check(Document::open(source.path).base == source.base, "Input mutated");
    auto run = prepareRun(source, a);
    check(Document::open(run / "seed.bin").base == a, "Launch seed");
    check(bytes(run / "data.bin").substr(0, FX_DATA_BYTES) == bytes("dist/fxdata-data.bin"), "Launch data");
    fs::remove_all(exportsDir);
    cout << n << " checkpoints verified\n";
}
int main(int argc, char **argv) {
    try {
        fs::path input = argc == 3 ? fs::absolute(argv[2]) : fs::path{};
        auto root = fs::canonical(argv[0]).parent_path();
        while (!root.empty() && !fs::exists(root / "cgfx-project.json") && root != root.root_path())
            root = root.parent_path();
        check(fs::exists(root / "cgfx-project.json"), "Keep SaveEditor.app inside CreatureGathererFX/build");
        fs::current_path(root);
        catalog.init();
        if (argc == 2 && string(argv[1]) == "--test") {
            tests();
            return 0;
        }
        if (argc == 3 && string(argv[1]) == "--inspect") {
            auto d = Document::open(input);
            auto s = d.base;
            cout << "Position " << xy(s.s.playerLocation) << "   Coins " << int(s.s.coins) << endl;
            for (auto i : s.s.partySlots)
                if (i != 255)
                    cout << catalog.names[s.slots[i].id] << " Lv " << int(levelFromExp(s.slots[i].exp)) << " HP " << s.hp(i) << endl;
            return 0;
        }
        return gui(argc == 2 && string(argv[1]) == "--smoke");
    } catch (exception &e) {
        cerr << e.what() << endl;
        return 1;
    }
}
