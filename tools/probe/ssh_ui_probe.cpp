// 默认离线；SSH 的 --local-transfer 额外验证本机测试服务器，不读取用户连接配置。
#include <fstream>
#include <iterator>
#if defined(_MSC_VER)
// 探针把应用源码和全部测试局部变量放进一个翻译单元，默认 1MB 栈在 Release 下会
// 栈溢出（0xC00000FD，表现为 --local-transfer 退出码 3221225725）。测试进程把栈
// 放大到 16MB；仅影响这个探针可执行文件，不改变应用产物。
#pragma comment(linker, "/STACK:16777216")
#endif
#define WinMain aino_ssh_entry
#include "../../src/ssh_client.cpp"
#undef WinMain

namespace {
std::string read_text_file(const std::string& path) {
    std::ifstream input(std::filesystem::u8path(path), std::ios::binary);
    return {std::istreambuf_iterator<char>(input), std::istreambuf_iterator<char>()};
}
int passed = 0, failed = 0;
void expect(bool ok, const char* name) {
    if (ok) ++passed;
    else { ++failed; std::printf("FAIL: %s\n", name); }
}

struct ExampleFrame {
    aino::Ui ui;
    aino::detail::GdiTextRenderer text;
    aino::detail::Canvas canvas;
    HDC dc = nullptr;
    HBITMAP bitmap = nullptr, previous = nullptr;
    ExampleFrame() {
        BITMAPINFO info{};
        info.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
        info.bmiHeader.biWidth = 960;
        info.bmiHeader.biHeight = -640;
        info.bmiHeader.biPlanes = 1;
        info.bmiHeader.biBitCount = 32;
        info.bmiHeader.biCompression = BI_RGB;
        void* pixels = nullptr;
        bitmap = CreateDIBSection(nullptr, &info, DIB_RGB_COLORS, &pixels, nullptr, 0);
        dc = CreateCompatibleDC(nullptr);
        previous = HBITMAP(SelectObject(dc, bitmap));
        canvas.px = static_cast<uint8_t*>(pixels);
        canvas.w = 960; canvas.h = 640; canvas.stride = 960 * 4;
        canvas.platform_dc = dc;
        text.init(1, {}, {});
        ui.impl->canvas = &canvas;
        ui.impl->text = &text;
    }
    ~ExampleFrame() {
        text.release();
        SelectObject(dc, previous);
        DeleteObject(bitmap);
        DeleteDC(dc);
    }
    template<class Draw> void frame(Draw draw, aino::Input in = {}) {
        ui.impl->input = in;
        ui.begin_frame(960, 640, 1.f / 60, 1);
        ui.clear(ui.theme().window_bg);
        draw();
        ui.end_frame();
    }
    template<class Draw> void click(Draw draw, float x, float y) {
        aino::Input in;
        in.mouse = {x, y};
        in.down[0] = in.pressed[0] = true;
        frame(draw, in);
        in.down[0] = in.pressed[0] = false;
        in.released[0] = true;
        frame(draw, in);
    }
    template<class Draw> void key(Draw draw, int code, bool ctrl = false) {
        aino::Input in;
        in.key_pressed[code] = true;
        in.key_ctrl[code] = ctrl;
        in.key_down[aino::KEY_CTRL] = ctrl;
        frame(draw, in);
    }
};
}

static void await_profiles(App& app) {
    const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(10);
    while (app.profiles_busy() && !app.profile_done.load()) {
        if (std::chrono::steady_clock::now() >= deadline) break;
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
    app.collect_profiles();
    expect(!app.profiles_busy(), "profile worker completes within deadline");
}
static bool commit_profile(App& app, const Profile& p, int index) {
    if (!save_profile(app, p, index)) return false;
    await_profiles(app);
    return app.profile_ok;
}

__declspec(noinline) static void probe_terminal_keyboard(ExampleFrame& f) {
    // 终端持有键盘焦点时，Tab 属于远端 shell，不能被 aino 的键盘无障碍
    // 焦点遍历抢走；否则焦点落到工具栏第一个按钮，随后的 Enter/空格会误触发它。
    App app;
    auto session = std::make_shared<Session>();
    session->ui_scope = 120;
    session->title = "keyboard";
    session->host = "host.example";
    session->user = "demo";
    session->term_focus = true;
    app.tabs.push_back(session);
    app.active = 0;
    app.show_start = false;
    auto workspace = [&] { draw_workspace(f.ui, app, f.ui.theme()); };
    aino::detail::drop_focus(f.ui.impl);
    f.frame(workspace);
    aino::Input tab;
    tab.key_pressed[aino::KEY_TAB] = true;
    tab.text_input = "\t";   // Windows / X11 同帧还会把 Tab 作为文本送来
    f.frame(workspace, tab);
    expect(f.ui.impl->focus_id == 0 && session->term_focus,
           "Tab in terminal stays with the terminal instead of moving aino focus");
    const bool sidebar = app.sidebar_open;
    aino::Input enter;
    enter.key_pressed[aino::KEY_ENTER] = true;
    f.frame(workspace, enter);
    expect(app.sidebar_open == sidebar, "terminal Enter does not activate a toolbar control");
    aino::Input space;
    space.key_pressed[aino::KEY_SPACE] = true;
    space.text_input = " ";
    f.frame(workspace, space);
    expect(app.sidebar_open == sidebar && f.ui.impl->focus_id == 0,
           "terminal Space does not activate a toolbar control");
    // 终端不再持有焦点时，Tab 焦点遍历应照常工作，避免修复把无障碍整体关掉。
    session->term_focus = false;
    aino::detail::drop_focus(f.ui.impl);
    f.frame(workspace);
    aino::Input tab_plain;
    tab_plain.key_pressed[aino::KEY_TAB] = true;
    f.frame(workspace, tab_plain);
    expect(f.ui.impl->focus_id != 0, "Tab focus traversal still works outside the terminal");
    app.shutdown_all();
}

__declspec(noinline) static void probe_mouse_focus(ExampleFrame& f) {
    // 鼠标点工具栏等动作控件后，动作只执行一次，键盘仍归终端；随后 Enter/空格/Tab
    // 不能在终端里再次触发该控件。点文本输入框时键盘才交给输入框，再点终端收回。
    App app;
    auto session = std::make_shared<Session>();
    session->ui_scope = 140;
    session->title = "focus";
    session->host = "host.example";
    session->user = "demo";
    session->term_focus = true;
    app.tabs.push_back(session);
    app.active = 0;
    app.show_start = false;
    app.sidebar_open = true;
    app.sidebar_page = 0;
    auto workspace = [&] { draw_workspace(f.ui, app, f.ui.theme()); };
    aino::detail::drop_focus(f.ui.impl);
    f.frame(workspace);

    const bool before = app.sidebar_open;
    f.click(workspace, 28, 28);
    expect(app.sidebar_open != before, "clicking the sidebar toggle still toggles once");
    expect(session->term_focus && f.ui.impl->focus_id == 0,
           "clicking a toolbar button leaves keyboard focus with the terminal");
    const bool after_click = app.sidebar_open;
    aino::Input enter;
    enter.key_pressed[aino::KEY_ENTER] = true;
    f.frame(workspace, enter);
    expect(app.sidebar_open == after_click && f.ui.impl->focus_id == 0,
           "Enter after a toolbar click stays in the terminal instead of re-activating the button");
    aino::Input space;
    space.key_pressed[aino::KEY_SPACE] = true;
    space.text_input = " ";
    f.frame(workspace, space);
    expect(app.sidebar_open == after_click && f.ui.impl->focus_id == 0,
           "Space after a toolbar click stays in the terminal instead of re-activating the button");
    aino::Input tab;
    tab.key_pressed[aino::KEY_TAB] = true;
    tab.text_input = "\t";
    f.frame(workspace, tab);
    expect(f.ui.impl->focus_id == 0 && session->term_focus,
           "Tab after a toolbar click still belongs to the terminal");

    // 侧栏搜索框是文本输入：点它时键盘归输入框（终端停止接收按键），输入进入过滤框。
    app.sidebar_open = true;
    app.sidebar_page = 0;
    f.frame(workspace);
    f.click(workspace, 120, 128);
    expect(!session->term_focus && f.ui.impl->focus_id != 0,
           "clicking a sidebar text field gives it the keyboard");
    aino::Input type;
    type.text_input = "x";
    f.frame(workspace, type);
    expect(app.profile_filter == "x", "typing edits the focused sidebar field");
    f.click(workspace, 520, 320);
    expect(session->term_focus && f.ui.impl->focus_id == 0,
           "clicking the terminal takes the keyboard back from the sidebar field");

    // SFTP 侧栏里的本地保存目录输入框同样是文本输入。
    app.sidebar_page = 1;
    app.download_dir.clear();
    f.frame(workspace);
    f.click(workspace, 80, 588);
    expect(!session->term_focus && f.ui.impl->focus_id != 0,
           "clicking the SFTP local directory field gives it the keyboard");
    aino::Input dir_type;
    dir_type.text_input = "d";
    f.frame(workspace, dir_type);
    expect(app.download_dir == "d", "typing edits the SFTP local directory field");
    f.click(workspace, 520, 320);
    expect(session->term_focus && f.ui.impl->focus_id == 0,
           "clicking the terminal takes the keyboard back from the SFTP field");

    // 关闭模态框（如连接编辑器）后，键盘回到活动会话终端，不留在已消失的控件上。
    session->term_focus = false;
    app.editor_open = true;
    f.frame(workspace);
    app.editor_open = false;
    f.frame(workspace);
    expect(session->term_focus && f.ui.impl->focus_id == 0,
           "closing the connection editor returns keyboard focus to the terminal");
    app.shutdown_all();
}

int main(int argc, char** argv) {
    // 所有持久化回归都重定向到专用目录；写入前先验证每条路径，失败即退出。
    struct TemporaryHome {
        std::filesystem::path root;
        std::string old;
        bool had_old = false;
        TemporaryHome() {
            if (const char* value = std::getenv("AINO_SSH_HOME")) { old = value; had_old = true; }
            root = std::filesystem::temp_directory_path() / ("aino-profile-" +
                std::to_string(GetCurrentProcessId()) + "-" + std::to_string(GetTickCount64()));
            std::filesystem::create_directories(root);
            _putenv_s("AINO_SSH_HOME", root.u8string().c_str());
        }
        ~TemporaryHome() {
            _putenv_s("AINO_SSH_HOME", had_old ? old.c_str() : "");
            std::error_code ec;
            std::filesystem::remove_all(root, ec);
        }
    } temporary_home;
    auto isolated = [&](const std::string& path) {
        const auto relative = std::filesystem::u8path(path).lexically_relative(temporary_home.root);
        return !relative.empty() && !relative.is_absolute() && *relative.begin() != "..";
    };
    if (!isolated(cfg_file()) || !isolated(download_file()) ||
        !isolated(ssh_config_path()) || !isolated(sshc::KnownHosts{}.path)) {
        std::puts("FAIL: refusing persistence tests outside the dedicated test home");
        return 1;
    }
    ExampleFrame f;
    {
        ProfileStore store;
        std::string decoded;
        {
            const std::string valid = "\"\\uD83D\\uDE00\"", invalid = "\"\\uZZZZ\"";
            JsonScan unicode(valid), broken(invalid);
            expect(unicode.str(&decoded) && decoded == "\xF0\x9F\x98\x80" && !broken.str(&decoded),
                   "profile migration decodes surrogate pairs and rejects invalid Unicode escapes");
        }
        const std::string damaged = "[{\"name\":\"damaged\",\"host\":\"example\",\"pass\":\"x:0z\",\"remember\":1}]";
        std::string error;
        expect(sshc::atomic_write_file(cfg_file(), damaged, &error), "prepare damaged legacy secret");
        auto loaded = store.load();
        expect(loaded.size() == 1 && loaded[0].secret_unavailable && loaded[0].stored_pass == "x:0z"
            && read_text_file(cfg_file()) == damaged, "loading damaged legacy secret preserves its original record");
        expect(store.save(loaded, &error) && store.load()[0].stored_pass == "x:0z",
               "saving unrelated profile fields preserves an unavailable legacy secret");
        const std::string truncated = "[{\"host\":\"example\",\"pass\":\"legacy\",\"remember\":1}";
        expect(sshc::atomic_write_file(cfg_file(), truncated, &error), "prepare truncated profile array");
        (void)store.load();
        expect(read_text_file(cfg_file()) == truncated && !store.warning.empty(),
               "automatic migration never overwrites an incomplete profile document");
        expect(!store.save(loaded, &error) && read_text_file(cfg_file()) == truncated,
               "ordinary save cannot overwrite an incomplete profile document");
        const std::string unknown = R"([{"host":"example","future":{"text":"}]\\\"[","array":[{},[1,-2.5e2,true,null]]}}])";
        expect(sshc::atomic_write_file(cfg_file(), unknown, &error), "prepare unknown nested fields");
        const auto parsed = store.load();
        expect(parsed.size() == 1 && !store.writable && !store.save(loaded, &error)
            && read_text_file(cfg_file()) == unknown, "nested strings and unknown fields survive a refused save");
        const std::string trailing = R"([{"host":"example"},])";
        expect(sshc::atomic_write_file(cfg_file(), trailing, &error), "prepare invalid trailing comma");
        expect(store.load().empty() && !store.save(loaded, &error), "invalid JSON is read-only");
        expect(sshc::atomic_write_file(cfg_file(), "[]", &error), "reset dedicated profile fixture");
    }
    expect(std::string(explain_fail(FailStage::KeyExchange).title) == "SSH 密钥交换失败",
           "key exchange failure has its own accurate title");
    expect(std::string(explain_fail(FailStage::KeyExchange).advice).find("WinCNG") != std::string::npos,
           "key exchange advice identifies the client crypto dependency");
    expect(std::string(explain_fail(FailStage::Handshake).title).find("不是 SSH") == std::string::npos &&
           std::string(explain_fail(FailStage::Handshake).advice).find("不是 SSH") == std::string::npos,
           "an incomplete handshake does not label the peer as a non SSH service");
    expect(std::string(explain_fail(FailStage::Auth).title).find("账号认证失败") != std::string::npos,
           "authentication rejection does not claim the password is wrong");
    expect(std::string(explain_fail(FailStage::Input).advice).find("尚未") != std::string::npos,
           "invalid local identity is distinct from server authentication failure");
    {
        App app;
        ProfileStore store;
        Profile dirty;
        dirty.host = " \t host.example \r\n";
        dirty.user = " aino\t\t\t\t";
        dirty.remember = true;
        dirty.pass = " \t sample pass \t ";
        expect(commit_profile(app, dirty, -1), "profile normalizes identity boundary whitespace");
        const auto saved = store.load();
        expect(saved.size() == 1 && saved[0].host == "host.example" && saved[0].user == "aino",
               "normalized host and username persist without invisible suffixes");
        expect(saved.size() == 1 && saved[0].pass == dirty.pass,
               "identity normalization preserves password bytes including whitespace");
        const auto original_secret = app.profiles[0].stored_pass;
        auto renamed = app.profiles[0];
        renamed.name = "renamed";
        expect(commit_profile(app, renamed, 0) && app.profiles[0].stored_pass == original_secret,
               "unchanged password reuses the protected value across metadata edits");
        const std::string before = read_text_file(cfg_file());
        dirty.user = "ai\tno";
        expect(!commit_profile(app, dirty, 0) && app.status.find("用户名") != std::string::npos &&
               read_text_file(cfg_file()) == before && app.profiles[0].user == "aino",
               "embedded username control rejects save without changing disk or model");
        dirty.user = "aino";
        dirty.host = "host\n.example";
        expect(!commit_profile(app, dirty, 0) && read_text_file(cfg_file()) == before,
               "embedded host control rejects save");
        Engine engine;
        std::string error;
        expect(!engine.connect("no-network.invalid", 22, "ai\tno", "unused", "", &error) &&
               engine.fail_stage() == FailStage::Input && error.find("用户名") != std::string::npos,
               "engine rejects malformed username before DNS or authentication");
        expect(!engine.connect("no-network.invalid", 0, "aino", "unused", "", &error) &&
               engine.fail_stage() == FailStage::Input,
               "engine rejects invalid port before network access");
        expect(!engine.connect("no-network.invalid", 22, "\t ", "unused", "", &error) &&
               engine.fail_stage() == FailStage::Input && error.find("用户名不能为空") != std::string::npos,
               "engine rejects empty normalized username before network access");
        engine.request_stop(); engine.request_stop();
        expect(!engine.connect("no-network.invalid", 22, "aino", "unused", "", &error)
            && error.find("取消") != std::string::npos,
            "permanent stop rejects a subsequent connection before DNS and is idempotent");
    }
    {
        App app;
        ProfileStore store;
        Profile profile;
        profile.name = "saved";
        profile.host = "original.example";
        expect(commit_profile(app, profile, -1), "save profile persists before publishing model");
        expect(store.load().size() == 1, "saved profile reloads");
        app.draft = profile;
        app.draft.host = "edited.example";
        app.editing = 0;
        app.editor_open = true;
        const HANDLE held = CreateFileW(std::filesystem::path(cfg_file()).c_str(), GENERIC_READ,
            FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr);
        expect(held != INVALID_HANDLE_VALUE, "block profile replacement for failure test");
        auto editor = [&] { draw_editor(f.ui, app, f.ui.theme()); };
        f.click(editor, 480, 475);
        await_profiles(app);
        expect(app.editor_open && app.draft.host == "edited.example" && app.profiles[0].host == profile.host,
               "failed save preserves editor draft and previously committed profile");
        expect(!app.status.empty(), "failed save reports an error");
        if (held != INVALID_HANDLE_VALUE) CloseHandle(held);
        expect(store.load()[0].host == profile.host, "failed save leaves disk profile unchanged");
        expect(commit_profile(app, app.draft, 0) && store.load()[0].host == "edited.example",
               "retry persists edited profile");
        expect(save_download_dir(temporary_home.root.string()) && load_download_dir() == temporary_home.root.string(),
               "download preference atomically round trips");
        std::string error;
        expect(ensure_ssh_config(ssh_config_path(), &error), "missing ssh config gets a template");
        expect(sshc::atomic_write_file(ssh_config_path(), "# original\n", &error), "prepare ssh config");
        expect(ensure_ssh_config(ssh_config_path(), &error) && read_text_file(ssh_config_path()) == "# original\n",
               "opening existing config preserves exact file contents");
        app.editor_open = false;
        std::string opened;
        const auto opener = [&](const std::string& target, std::string*) { opened = target; return true; };
        expect(open_config_file(app, ssh_config_path(), opener) && opened == ssh_config_path() && !app.modal_open(),
               "config opens the actual file externally without an embedded editor");
        expect(read_text_file(ssh_config_path()) == "# original\n", "external opening does not rewrite config");
        expect(!open_config_file(app, ssh_config_path(), [](const std::string&, std::string* why) {
            *why = "editor launch failed"; return false;
        }) && app.status == "editor launch failed", "external editor failure is visible");
        const auto directory = temporary_home.root / "not-a-file";
        std::filesystem::create_directory(directory);
        opened.clear();
        expect(!open_config_file(app, directory.u8string(), opener) && opened.empty(),
               "invalid config path does not launch an editor");
        g_block_input = false;
    }
    std::string password;
    bool reveal = false;
    const Rect box(40, 40, 240, 30);
    auto draw = [&] { password_field(f.ui, f.ui.theme(), &password, &reveal, box); };
    f.frame(draw);
    f.click(draw, 60, 55);
    aino::Input typed;
    typed.text_input = "密钥😀";
    f.frame(draw, typed);
    expect(password == "密钥😀", "password accepts UTF-8");
    f.key(draw, aino::KEY_BACKSPACE);
    expect(password == "密钥", "backspace removes a whole Unicode character");
    f.key(draw, 'A', true);
    // 与真实输入间隔一致：组合键后的短暂 WM_CHAR 抑制结束后再输入。
    for (int i = 0; i < 10; ++i) f.frame(draw);
    typed.text_input = "替换";
    f.frame(draw, typed);
    expect(password == "替换", "selection replaces password");
    f.key(draw, 'Z', true);
    expect(password == "密钥", "password supports undo");
    f.click(draw, 266, 55);
    expect(reveal && password == "密钥", "eye reveals without modifying password");
    f.click(draw, 266, 55);
    expect(!reveal && password == "密钥", "eye hides without modifying password");
    std::string clipboard;
    f.ui.impl->get_clipboard_async = [&](auto complete) { complete(std::string("粘贴")); };
    f.ui.impl->try_set_clipboard = [&](const std::string& value) { clipboard = value; return true; };
    f.click(draw, 60, 55);
    f.key(draw, 'A', true);
    f.key(draw, 'V', true);
    expect(password == "粘贴", "password supports paste");
    f.key(draw, 'A', true);
    f.key(draw, 'C', true);
    expect(clipboard.empty(), "secret input does not copy password");
    int clicks = 0;
    auto button = [&] {
        if (dlg_button(f.ui, "连接", Rect(40, 120, 100, 28), Btn::Primary)) ++clicks;
    };
    g_block_input = true;
    f.click(button, 80, 134);
    expect(clicks == 0, "modal blocks underlying native button");
    g_block_input = false;
    f.click(button, 80, 134);
    expect(clicks == 1, "native dialog button activates after unblock");
    auto tool = [&] {
        if (tool_button(f.ui, "删除", Rect(40, 180, 100, 28), true)) ++clicks;
    };
    g_block_input = true;
    f.click(tool, 80, 194);
    expect(clicks == 1, "modal blocks underlying tool button");
    g_block_input = false;
    {
        App app;
        for (const char* title : {"one", "two", "three"}) {
            auto session = std::make_shared<Session>();
            session->title = title;
            app.tabs.push_back(session);
        }
        app.active = 0;
        auto tabs = [&] { draw_tabs(f.ui, app, f.ui.theme(), {0, 0, 960, 40}); };
        const float first_w = f.ui.text_width("one", 12.5f, 500) + 70.0f;
        f.click(tabs, 96 + first_w + 25, 20);
        expect(app.active == 1 && !app.show_start, "native tabs return from home to selected session");
        expect(app.tabs[1]->term_focus, "selecting a session tab returns keyboard focus to its terminal");
        const auto selected = app.tabs[1];
        g_block_input = true;
        f.click(tabs, 118, 20);
        f.click(tabs, 96 + first_w - 15, 20);
        f.click(tabs, 936, 20);
        expect(app.active == 1 && app.tabs.size() == 3 && !app.show_start,
               "modal blocks tab selection, close and new controls");
        g_block_input = false;
        f.click(tabs, 96 + first_w - 15, 20);
        expect(app.tabs.size() == 2 && app.active == 0 && app.tabs[0] == selected,
               "closing earlier tab preserves the selected session");
        f.click(tabs, 936, 20);
        expect(app.show_start && app.tabs.size() == 2, "native new button opens home without closing sessions");
        f.click(tabs, 118, 20);
        expect(!app.show_start && app.tabs[app.active] == selected, "selected session remains reachable from home");
        const float second_w = f.ui.text_width("two", 12.5f, 500) + 70.0f;
        f.click(tabs, 96 + second_w - 15, 20);
        expect(app.tabs.size() == 1 && app.active == 0 && !app.show_start,
               "closing active tab selects remaining session");
        const float last_w = f.ui.text_width("three", 12.5f, 500) + 70.0f;
        f.click(tabs, 96 + last_w - 15, 20);
        expect(app.tabs.empty() && app.active == -1 && app.show_start, "last native tab closes safely to home");
        for (int i = 0; i < 9; ++i) {
            auto session = std::make_shared<Session>();
            session->title = std::string(80, 'x') + std::to_string(i);
            app.tabs.push_back(session);
        }
        app.active = 8;
        app.show_start = false;
        f.frame(tabs);
        f.click(tabs, 936, 20);
        expect(app.show_start && app.tabs.size() == 9, "overflow tabs leave new button reachable");
        app.shutdown_all();
    }
    {
        App app;
        for (int i = 0; i < 12; ++i) {
            Profile p;
            p.name = "Development " + std::to_string(i + 1);
            p.host = "server.example.com";
            p.user = "demo";
            p.src = i < 10 ? 0 : 1;
            app.profiles.push_back(p);
        }
        auto toolbar = [&] { draw_toolbar(f.ui, app, f.ui.theme()); };
        g_block_input = true;
        f.click(toolbar, 216, 28);
        expect(!app.editor_open, "workspace toolbar respects modal blocking");
        g_block_input = false;
        f.click(toolbar, 216, 28);
        expect(app.editor_open && app.editing == -1, "toolbar opens a new connection editor");
        app.editor_open = false;
        auto home = [&] { draw_workspace(f.ui, app, f.ui.theme()); };
        f.frame(home);
        const auto layout = workspace_layout(f.ui, app);
        const float card_right = layout.content.right() - 28;
        const float row_middle = layout.content.y + 108 + 8 + 38 + 38;
        f.click(home, card_right - 120, row_middle);
        expect(app.editor_open && app.editing == 0 && app.draft.host == "server.example.com",
               "grouped row edits the correct profile");
        app.editor_open = false;
        f.click(home, card_right - 194, row_middle);
        expect(app.ask_open && app.ask_index == 0, "grouped row connects the correct profile");
        app.ask_open = false;
        f.frame(home);
        aino::Input wheel;
        wheel.mouse = {600, 400};
        wheel.wheel = -1000;
        f.frame(home, wheel);
        const Rect list(layout.content.x, layout.content.y + 108, layout.content.w, layout.content.h - 108);
        expect(f.ui.scroll_offset(list) > 0, "long connection groups scroll");
        expect(app.profiles.size() == 12 && app.profiles.back().src == 1,
               "grouping and scrolling preserve profiles and sources");
        expect(matches_profile(app.profiles.front(), "SERVER.EXAMPLE") && matches_profile(app.profiles.front(), "development"),
               "connection search matches host and name without ASCII case sensitivity");
        const auto wrapped = wrap_text(f.ui, std::string(180, 'w') + "中文主机名称", 12, 120);
        bool fits = wrapped.size() > 1;
        for (const auto& line : wrapped) fits = fits && f.ui.text_width(line, 12) <= 120.1f;
        expect(fits, "long Latin and CJK labels wrap within measured width");
        app.profile_filter = "server";
        f.click(home, 28, 28);
        expect(!app.sidebar_open && workspace_layout(f.ui, app).content.x == 0 && app.profiles.size() == 12,
               "collapsing sidebar expands workspace without resetting connections");
        f.click(home, 28, 28);
        expect(app.sidebar_open && app.profile_filter == "server", "expanding sidebar preserves search state");
        app.profile_filter.clear();
        app.sidebar_page = 1;
        f.frame(home);
        expect(app.tabs.empty(), "opening remote files without a session does not create a connection");
        app.sidebar_page = 0;
        f.frame(home);
        const float original_sidebar = app.sidebar_width;
        aino::Input drag;
        drag.mouse = {original_sidebar + 3.5f, 300};
        drag.down[0] = drag.pressed[0] = true;
        f.frame(home, drag);
        drag.pressed[0] = false;
        drag.mouse.x = 412;
        f.frame(home, drag);
        drag.down[0] = false;
        drag.released[0] = true;
        f.frame(home, drag);
        expect(app.sidebar_width > original_sidebar + 50 && workspace_layout(f.ui, app).content.w >= 460,
               "native splitter resizes sidebar while protecting terminal width");
        app.sidebar_width = original_sidebar;
        if (const char* path = std::getenv("AINO_SSH_UI_SHOT")) {
            // 离线样本用于人工查看，不读取用户配置或建立连接。
            app.profiles.resize(4);
            app.profiles.back().src = 1;
            f.ui.set_theme(aino::Theme::dark());
            f.frame(home);
            GdiFlush();
            BITMAPFILEHEADER file{};
            BITMAPINFOHEADER info{};
            info.biSize = sizeof(info);
            info.biWidth = f.canvas.w;
            info.biHeight = -f.canvas.h;
            info.biPlanes = 1;
            info.biBitCount = 32;
            file.bfType = 0x4d42;
            file.bfOffBits = sizeof(file) + sizeof(info);
            file.bfSize = file.bfOffBits + f.canvas.stride * f.canvas.h;
            if (FILE* out = std::fopen(path, "wb")) {
                std::fwrite(&file, sizeof(file), 1, out);
                std::fwrite(&info, sizeof(info), 1, out);
                std::fwrite(f.canvas.px, f.canvas.stride * f.canvas.h, 1, out);
                std::fclose(out);
            }
        }
    }
    {
        App app;
        auto session = std::make_shared<Session>();
        session->ui_scope = 100;
        session->title = "retained session";
        session->host = "host.example";
        session->user = "demo";
        session->sftp_path = "/home/demo";
        const std::string output = "retained terminal contents";
        session->term.feed(output.data(), output.size());
        for (int i = 0; i < 40; ++i) {
            Entry entry;
            entry.name = "file-" + std::to_string(i) + ".txt";
            session->entries.push_back(entry);
        }
        app.tabs.push_back(session);
        app.active = 0;
        app.show_start = false;
        app.sidebar_page = 1;
        auto workspace = [&] { draw_workspace(f.ui, app, f.ui.theme()); };
        f.frame(workspace);
        const float before_width = session->r_term.w;
        f.click(workspace, 28, 28);
        expect(!app.sidebar_open && session->r_term.w > before_width && app.tabs[0] == session &&
               session->term.line_text(0).find("retained terminal contents") != std::string::npos,
               "terminal expands without resetting session or terminal output");
        f.click(workspace, 28, 28);
        aino::Input wheel;
        wheel.mouse = {150, 300};
        wheel.wheel = -1000;
        f.frame(workspace, wheel);
        const auto rows = sftp_rows(f.ui, *session, session->r_list.w - 10);
        f.click(workspace, 120, session->r_list.bottom() - 8 - rows.back().height * .5f);
        expect(session->sel == int(session->entries.size()), "last remote file remains reachable above fixed actions");
        const float sidebar = app.sidebar_width;
        app.editor_open = true;
        aino::Input drag;
        drag.mouse = {sidebar + 3.5f, 300};
        drag.down[0] = drag.pressed[0] = true;
        f.frame(workspace, drag);
        drag.pressed[0] = false;
        drag.mouse.x += 60;
        f.frame(workspace, drag);
        expect(app.sidebar_width == sidebar && app.tabs.size() == 1,
               "modal blocks splitter changes and underlying session actions");
        app.editor_open = false;
        g_block_input = false;
        app.shutdown_all();
    }
    probe_terminal_keyboard(f);
    probe_mouse_focus(f);
    if (argc > 1 && std::string(argv[1]) == "--local-transfer") {
        Session session;
        std::string error;
        const int port = argc > 2 ? std::atoi(argv[2]) : 2222;
        const bool connected = session.engine.connect("127.0.0.1", port, "demo", "demo", "", &error);
        expect(connected, "local SSH connection");
        if (!connected) { std::printf("%s\n", error.c_str()); return 1; }
        expect(session.engine.open_shell(80, 24, &error), "local shell opens");
        session.engine.start_reader();
        expect(session.engine.open_sftp(&error), "local SFTP opens");
        std::string body(1024 * 1024, '\0');
        for (size_t i = 0; i < body.size(); ++i) body[i] = char(i % 251);
        const std::string local = "build/session-upload.bin", back = "build/session-download.bin";
        { std::ofstream out(local, std::ios::binary); out.write(body.data(), body.size()); }
        auto wait_transfer = [&] {
            const auto end = std::chrono::steady_clock::now() + std::chrono::seconds(20);
            while (session.xfer_running && std::chrono::steady_clock::now() < end)
                std::this_thread::sleep_for(std::chrono::milliseconds(5));
            return !session.xfer_running;
        };
        expect(start_transfer(session, true, local, "/session-probe.bin", nullptr), "upload starts");
        auto listing = std::async(std::launch::async, [&] {
            std::vector<Entry> entries;
            std::string list_error;
            return session.engine.list("/", &entries, &list_error);
        });
        session.engine.request_pty_resize(90, 28);
        session.engine.request_pty_resize(100, 32);
        expect(wait_transfer(), "upload completes without UI frames");
        expect(listing.get(), "directory commands and transfer share the I/O owner");
        auto transfer = session.transfer_snapshot();
        expect(transfer.finished && transfer.error.empty() && transfer.done == body.size(),
               "upload snapshot has exact byte count");
        const auto resize_end = std::chrono::steady_clock::now() + std::chrono::seconds(3);
        while (session.engine.pty_cols() != 100 && std::chrono::steady_clock::now() < resize_end)
            std::this_thread::sleep_for(std::chrono::milliseconds(5));
        expect(session.engine.pty_cols() == 100 && session.engine.pty_rows() == 32,
               "background reader applies latest PTY size");
        expect(start_transfer(session, false, back, "/session-probe.bin", nullptr), "download starts");
        expect(wait_transfer(), "download completes without UI frames");
        { std::ifstream in(back, std::ios::binary);
          std::string got((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
          expect(got == body, "download exactly matches upload"); }
        session.engine.unlink("/missing-probe.bin", &error);
        expect(start_transfer(session, false, back, "/missing-probe.bin", nullptr), "missing download starts");
        expect(wait_transfer() && !session.transfer_snapshot().error.empty(), "missing remote reports error");
        expect(start_transfer(session, true, local, "/missing-probe/file.bin", nullptr), "invalid target starts");
        expect(wait_transfer() && !session.transfer_snapshot().error.empty(), "invalid target reports error");
        expect(!session.engine.transfer_snapshot().resources_open,
               "failed setup closes transfer handles");
        expect(start_transfer(session, false, "build/missing-probe/file.bin", "/session-probe.bin", nullptr),
               "unwritable local target starts");
        expect(wait_transfer() && !session.transfer_snapshot().error.empty(), "local open failure reports error");
        expect(!session.engine.transfer_snapshot().resources_open, "local failure closes remote handle");
        expect(start_transfer(session, true, local, "/session-cancel.bin", nullptr), "cancel transfer starts");
        const auto cancel_start = std::chrono::steady_clock::now();
        session.xfer_cancel = true;
        session.engine.request_transfer_cancel();
        expect(wait_transfer() && session.transfer_snapshot().error == "已取消", "transfer cancels in background");
        expect(std::chrono::steady_clock::now() - cancel_start < std::chrono::seconds(3),
               "cancel wakes the I/O owner promptly on the local server");
        // 成功提交后再取消不能改写成功结果。此段直接使用 Engine，保留 finalized 状态。
        session.engine.start_upload(local, "/session-finalized.bin");
        const auto finish_end = std::chrono::steady_clock::now() + std::chrono::seconds(20);
        while (session.engine.transfer_busy() && std::chrono::steady_clock::now() < finish_end)
            session.engine.xfer_step();
        expect(!session.engine.transfer_busy() && session.engine.transfer_snapshot().error.empty(), "direct upload commits");
        session.engine.cancel_transfer();
        expect(session.engine.transfer_snapshot().error.empty(), "late cancel preserves committed success");
        session.engine.clear_transfer();
        session.engine.send("unicode\r");
        std::this_thread::sleep_for(std::chrono::milliseconds(200));
        update_session(session);
        expect(!session.engine.has_output(), "hidden session output is consumed");
        std::string screen;
        for (int row = 0; row < session.term.total_lines(); ++row) screen += session.term.line_text(row);
        expect(screen.find("你好，世界！") != std::string::npos, "hidden terminal processes UTF-8 output");
        expect(start_transfer(session, true, local, "/session-shutdown.bin", nullptr), "shutdown transfer starts");
        session.shutdown();
        expect(!session.xfer_running && !session.engine.connected(), "shutdown joins worker before disconnect");
    }
    std::printf("%d passed, %d failed\n", passed, failed);
    return failed ? 1 : 0;
}
