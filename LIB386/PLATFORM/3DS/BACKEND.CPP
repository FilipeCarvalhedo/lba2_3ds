#include <PLATFORM/PLATFORM.H>

#include "BRIDGE.H"

#include <3ds.h>

#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

struct PlatformGamepad {
    uint32_t id;
};

namespace {
const uint32_t kGamepadId = 1;
const uint32_t kScreenWidth = 400;
const uint32_t kScreenHeight = 240;
const char kBasePath[] = "sdmc:/3ds/lba2cc/";
const char kUserPath[] = "sdmc:/3ds/lba2cc/user/";
const char kGamePath[] = "sdmc:/lba2/";
char s_error[256] = "";
bool s_systemInitialized = false;
bool s_windowInitialized = false;
bool s_windowCreated = false;
bool s_quitPending = false;
uint32_t s_renderWidth = 640;
uint32_t s_renderHeight = 480;
ThreeDSInput s_input = {};
uint8_t s_keyboard[PLATFORM_SCANCODE_COUNT] = {};
PlatformGamepad s_gamepad = {kGamepadId};
PrintConsole s_dialogConsole;

bool Fail(const char *message) {
    snprintf(s_error, sizeof(s_error), "%s", message ? message : "3DS platform error");
    Platform_Log(PLATFORM_LOG_ERROR, "%s", s_error);
    return false;
}

bool Ready() { return true; }
void Noop() {}
void IgnoreBool(bool) {}
void IgnoreFullscreen(bool) {}

const char *Error() { return s_error; }
void ClearError() { s_error[0] = '\0'; }
uint64_t Ticks() { return osGetTime(); }
uint64_t Counter() { return svcGetSystemTick(); }
uint64_t Frequency() { return SYSCLOCK_ARM11; }
void Delay(uint32_t milliseconds) { svcSleepThread((int64_t)milliseconds * 1000000); }
uint64_t ThreadId() {
    u32 thread_id = 0;
    return R_SUCCEEDED(svcGetThreadId(&thread_id, CUR_THREAD_HANDLE)) ? thread_id : 0;
}
int32_t CpuCount() { return 1; }
int32_t RamMb() { return (int32_t)(osGetMemRegionSize(MEMREGION_APPLICATION) / (1024 * 1024)); }
const char *PlatformName() { return "Nintendo 3DS"; }
void LogOutput(PlatformLogFn, void *) {}

bool SystemInit() {
    if (!s_systemInitialized) {
#if defined(LBA2_3DS_SPEEDUP) || defined(LBA2_3DS_PERF_DIAGNOSTICS)
    bool isNew3ds = false;
    Result modelResult = APT_CheckNew3DS(&isNew3ds);
    if (R_SUCCEEDED(modelResult) && isNew3ds) {
#ifdef LBA2_3DS_SPEEDUP
        osSetSpeedupEnable(true);
        Platform_Log(PLATFORM_LOG_INFO, "3DS CPU: requested New 3DS speedup and L2 cache");
#else
        osSetSpeedupEnable(false);
        Platform_Log(PLATFORM_LOG_INFO, "3DS CPU: requested standard speed and no L2 cache");
#endif
    } else {
        Platform_Log(PLATFORM_LOG_WARN, "3DS CPU: New 3DS detection failed or unsupported (0x%08lx)",
             (unsigned long)modelResult);
    }
#endif
        ThreeDS_Init();
        s_systemInitialized = true;
    }
    return true;
}
void SystemShutdown() {
    if (s_systemInitialized) {
        ThreeDS_Shutdown();
        s_systemInitialized = false;
    }
}
bool NoHeadless() { return Fail("The 3DS backend requires its physical display"); }

bool EventsInit() { return Ready(); }
void EventsPump() {
    ThreeDSInput input;
    if (ThreeDS_Poll(&input)) {
        s_input = input;
        memset(s_keyboard, 0, sizeof(s_keyboard));
        if (input.virtual_key < PLATFORM_SCANCODE_COUNT)
            s_keyboard[input.virtual_key] = input.virtual_key != 0;
    } else
        s_quitPending = true;
}
bool EventsPoll(PlatformEvent *event) {
    if (!event)
        return Fail("Missing 3DS event output");
    if (!s_quitPending)
        return false;
    memset(event, 0, sizeof(*event));
    event->type = PLATFORM_EVENT_QUIT;
    s_quitPending = false;
    return true;
}

bool WindowInit(const char *) {
    if (!s_systemInitialized)
        return Fail("3DS display is not initialized");
    s_windowInitialized = true;
    return true;
}
void WindowShutdown() {
    s_windowCreated = false;
    s_windowInitialized = false;
}
bool WindowInitialized() { return s_windowInitialized; }
bool WindowCreate(uint32_t width, uint32_t height, bool) {
    if (!s_windowInitialized || s_windowCreated || !width || !height)
        return Fail("Invalid 3DS presentation surface creation");
    s_renderWidth = width;
    s_renderHeight = height;
    s_windowCreated = true;
    return true;
}
void WindowDestroy() { s_windowCreated = false; }
bool WindowResize(uint32_t width, uint32_t height, bool) {
    if (!s_windowCreated || !width || !height)
        return Fail("Invalid 3DS framebuffer dimensions");
    s_renderWidth = width;
    s_renderHeight = height;
    return true;
}
bool WindowSize(int32_t *width, int32_t *height) {
    if (!width || !height)
        return Fail("Missing 3DS window dimensions output");
    *width = (int32_t)kScreenWidth;
    *height = (int32_t)kScreenHeight;
    return true;
}
bool DisplaySize(uint32_t *width, uint32_t *height) {
    if (!width || !height)
        return Fail("Missing 3DS display dimensions output");
    *width = kScreenWidth;
    *height = kScreenHeight;
    return true;
}
void SurfaceCoords(int32_t x, int32_t y, int32_t *screen_x, int32_t *screen_y) {
    if (!screen_x || !screen_y) {
        Fail("Missing 3DS surface-coordinate output");
        return;
    }
    *screen_x = x < 0 ? 0 : x >= (int32_t)s_renderWidth ? (int32_t)s_renderWidth - 1 : x;
    *screen_y = y < 0 ? 0 : y >= (int32_t)s_renderHeight ? (int32_t)s_renderHeight - 1 : y;
}
void SetFullscreen(bool) {}
bool Fullscreen() { return true; }
void SetVsync(bool) {}
bool SetPresentFilter(PlatformPresentFilter filter) {
    return filter == PLATFORM_FILTER_NEAREST || Fail("The 3DS backend supports nearest-neighbour scaling only");
}
void SetRelativeMouse(bool) {}
void SetMouseGrab(bool) {}
bool Present(const PlatformFrame *frame) {
    if (!s_windowCreated)
        return Fail("3DS presentation surface is not created");
    return ThreeDS_Present(frame) || Fail("Unable to present the frame on the 3DS top screen");
}
bool SetSurface(PlatformSurfaceKind kind) {
    return kind == PLATFORM_SURFACE_SOFTWARE || Fail("The 3DS backend supports software presentation only");
}
PlatformSurfaceKind Surface() { return PLATFORM_SURFACE_SOFTWARE; }
bool DrawableSize(uint32_t *width, uint32_t *height) { return DisplaySize(width, height); }
const GpuRendererBackend *NoGpuRenderer() { return NULL; }
bool NoGL() { return Fail("The 3DS backend has no OpenGL context"); }
void NoGLAction() {}
bool NoGLInterval(int32_t) { return NoGL(); }
void *NoGLProc(const char *) {
    Fail("The 3DS backend has no OpenGL context");
    return NULL;
}

const uint8_t *Keyboard() { return s_keyboard; }
uint32_t Keycode(int32_t scancode, uint16_t) {
    if (scancode >= PLATFORM_SCANCODE_A && scancode <= PLATFORM_SCANCODE_Z)
        return (uint32_t)('a' + scancode - PLATFORM_SCANCODE_A);
    if (scancode >= PLATFORM_SCANCODE_1 && scancode <= PLATFORM_SCANCODE_9)
        return (uint32_t)('1' + scancode - PLATFORM_SCANCODE_1);
    if (scancode == PLATFORM_SCANCODE_0)
        return '0';
    if (scancode == PLATFORM_SCANCODE_RETURN)
        return PLATFORM_KEYCODE_RETURN;
    if (scancode == PLATFORM_SCANCODE_ESCAPE)
        return PLATFORM_KEYCODE_ESCAPE;
    if (scancode == PLATFORM_SCANCODE_SPACE)
        return PLATFORM_KEYCODE_SPACE;
    return scancode > PLATFORM_SCANCODE_UNKNOWN && scancode < PLATFORM_SCANCODE_COUNT
               ? PLATFORM_SCANCODE_TO_KEYCODE(scancode)
               : 0;
}
const char *ScancodeName(int32_t scancode) {
    if (scancode >= PLATFORM_SCANCODE_A && scancode <= PLATFORM_SCANCODE_Z) {
        static char name[2];
        name[0] = (char)('A' + scancode - PLATFORM_SCANCODE_A);
        name[1] = '\0';
        return name;
    }
    switch (scancode) {
    case PLATFORM_SCANCODE_RETURN: return "Return";
    case PLATFORM_SCANCODE_ESCAPE: return "Escape";
    case PLATFORM_SCANCODE_SPACE: return "Space";
    case PLATFORM_SCANCODE_UP: return "Up";
    case PLATFORM_SCANCODE_DOWN: return "Down";
    case PLATFORM_SCANCODE_LEFT: return "Left";
    case PLATFORM_SCANCODE_RIGHT: return "Right";
    default: return "";
    }
}
uint16_t Modifiers() { return PLATFORM_KMOD_NONE; }
void TextInput(bool) {}
void CursorVisible(bool) {}
bool InitGamepads() { return true; }
void ShutdownGamepads() {}
uint32_t *Gamepads(int32_t *count) {
    if (!count) {
        Fail("Missing 3DS gamepad count output");
        return NULL;
    }
    uint32_t *ids = (uint32_t *)malloc(2 * sizeof(uint32_t));
    if (!ids) {
        Fail("Unable to allocate 3DS gamepad list");
        return NULL;
    }
    ids[0] = kGamepadId;
    ids[1] = 0;
    *count = 1;
    return ids;
}
PlatformGamepad *OpenGamepad(uint32_t id) {
    if (id == kGamepadId)
        return &s_gamepad;
    Fail("Unknown 3DS gamepad");
    return NULL;
}
void CloseGamepad(PlatformGamepad *) {}
const char *GamepadName(PlatformGamepad *pad) {
    return pad == &s_gamepad ? "New Nintendo 3DS controls" : "";
}
bool GamepadButton(PlatformGamepad *pad, PlatformGamepadButton button) {
    if (pad != &s_gamepad)
        return Fail("Invalid 3DS gamepad");
    uint32_t mask = 0;
    switch (button) {
    case PLATFORM_GAMEPAD_BUTTON_SOUTH: mask = THREEDS_B; break;
    case PLATFORM_GAMEPAD_BUTTON_EAST: mask = THREEDS_A; break;
    case PLATFORM_GAMEPAD_BUTTON_WEST: mask = THREEDS_Y; break;
    case PLATFORM_GAMEPAD_BUTTON_NORTH: mask = THREEDS_X; break;
    case PLATFORM_GAMEPAD_BUTTON_BACK: mask = THREEDS_SELECT; break;
    case PLATFORM_GAMEPAD_BUTTON_START: mask = THREEDS_START; break;
    case PLATFORM_GAMEPAD_BUTTON_LEFT_SHOULDER: mask = THREEDS_L; break;
    case PLATFORM_GAMEPAD_BUTTON_RIGHT_SHOULDER: mask = THREEDS_R; break;
    case PLATFORM_GAMEPAD_BUTTON_DPAD_UP: mask = THREEDS_UP; break;
    case PLATFORM_GAMEPAD_BUTTON_DPAD_DOWN: mask = THREEDS_DOWN; break;
    case PLATFORM_GAMEPAD_BUTTON_DPAD_LEFT: mask = THREEDS_LEFT; break;
    case PLATFORM_GAMEPAD_BUTTON_DPAD_RIGHT: mask = THREEDS_RIGHT; break;
    default: return false;
    }
    return (s_input.buttons & mask) != 0;
}
int16_t GamepadAxis(PlatformGamepad *pad, PlatformGamepadAxis axis) {
    if (pad != &s_gamepad) {
        Fail("Invalid 3DS gamepad");
        return 0;
    }
    int32_t value = 0;
    if (axis == PLATFORM_GAMEPAD_AXIS_LEFTX)
        value = s_input.circle_x;
    else if (axis == PLATFORM_GAMEPAD_AXIS_LEFTY)
        value = -s_input.circle_y;
    else if (axis == PLATFORM_GAMEPAD_AXIS_LEFT_TRIGGER)
        return (s_input.buttons & THREEDS_ZL) ? INT16_MAX : 0;
    else if (axis == PLATFORM_GAMEPAD_AXIS_RIGHT_TRIGGER)
        return (s_input.buttons & THREEDS_ZR) ? INT16_MAX : 0;
    else
        return 0;
    if (value > 156) value = 156;
    if (value < -156) value = -156;
    return (int16_t)(value * INT16_MAX / 156);
}

char *CopyPath(const char *path) {
    const size_t length = strlen(path) + 1;
    char *copy = (char *)malloc(length);
    if (copy)
        memcpy(copy, path, length);
    else
        Fail("Unable to allocate 3DS path");
    return copy;
}
bool MakeDirectories(const char *path) {
    char copy[1024];
    if (!path || !*path || strlen(path) >= sizeof(copy))
        return Fail("Invalid 3DS directory path");
    strcpy(copy, path);
    size_t root = 0;
    if (strncmp(copy, "sdmc:/", 6) == 0)
        root = 6;
    else if (copy[0] == '/')
        root = 1;

    const size_t length = strlen(copy);
    for (size_t i = root; i <= length; ++i) {
        if (copy[i] != '/' && copy[i] != '\0')
            continue;
        if (i == root)
            continue;
        const char saved = copy[i];
        copy[i] = '\0';
        if (mkdir(copy, 0777) != 0) {
            struct stat info;
            if (errno != EEXIST || stat(copy, &info) != 0 || !S_ISDIR(info.st_mode)) {
                copy[i] = saved;
                return Fail("Unable to create 3DS directory");
            }
        }
        copy[i] = saved;
    }
    return true;
}
const char *BasePath() { return kBasePath; }
char *CurrentDirectory() { return CopyPath(kBasePath); }
char *Preferences(const char *, const char *) {
    if (!MakeDirectories(kUserPath))
        return NULL;
    return CopyPath(kUserPath);
}
const char *HomePath() { return "sdmc:/"; }
bool CreateDirectory(const char *path) { return MakeDirectories(path); }
bool RemovePath(const char *path) {
    struct stat info;
    if (!path || !*path)
        return Fail("Empty 3DS path");
    if (stat(path, &info) != 0)
        return errno == ENOENT || Fail("Unable to inspect 3DS path");
    if (S_ISDIR(info.st_mode))
        return rmdir(path) == 0 || Fail("Unable to remove 3DS directory");
    return remove(path) == 0 || Fail("Unable to remove 3DS file");
}
bool MessageBox(PlatformMessageKind, const char *title, const char *message) {
    consoleInit(GFX_BOTTOM, &s_dialogConsole);
    consoleSelect(&s_dialogConsole);
    consoleClear();
    printf("%s\n\n%s\n\nGame files: sdmc:/lba2/\nSaves/logs: %s\n", title, message, kUserPath);
    printf("\nPress A to continue.");
    gfxFlushBuffers();
    gfxScreenSwapBuffers(GFX_BOTTOM, false);
    while (aptMainLoop()) {
        hidScanInput();
        if (hidKeysDown() & KEY_A)
            break;
        gspWaitForVBlank();
    }
    return true;
}
PlatformFolderDialog *BeginFolderDialog(const char *) {
    Fail("The 3DS backend has no folder picker; game files must be in sdmc:/lba2/");
    return NULL;
}
PlatformDialogResult PollFolderDialog(PlatformFolderDialog *, const char **path) {
    if (path)
        *path = NULL;
    return PLATFORM_DIALOG_ERROR;
}
void EndFolderDialog(PlatformFolderDialog *) {}
bool SetClipboard(const char *) { return Fail("The 3DS backend has no clipboard"); }
char *GetClipboard() {
    Fail("The 3DS backend has no clipboard");
    return NULL;
}

PlatformInterface Interface() {
    PlatformInterface api = {};
    api.name = "3ds";
    api.capabilities.windowed = false;
    api.capabilities.transient_window_loss = true;
    api.system.init = SystemInit;
    api.system.shutdown = SystemShutdown;
    api.system.set_headless = NoHeadless;
    api.system.set_hidden_window = NoHeadless;
    api.system.get_error = Error;
    api.system.clear_error = ClearError;
    api.system.ticks_ms = Ticks;
    api.system.delay_ms = Delay;
    api.system.performance_counter = Counter;
    api.system.performance_frequency = Frequency;
    api.system.thread_id = ThreadId;
    api.system.cpu_count = CpuCount;
    api.system.ram_mb = RamMb;
    api.system.platform_name = PlatformName;
    api.system.set_log_output = LogOutput;
    api.events.init = EventsInit;
    api.events.shutdown = Noop;
    api.events.pump = EventsPump;
    api.events.poll = EventsPoll;
    api.window.init = WindowInit;
    api.window.shutdown = WindowShutdown;
    api.window.initialized = WindowInitialized;
    api.window.create = WindowCreate;
    api.window.destroy = WindowDestroy;
    api.window.resize = WindowResize;
    api.window.size = WindowSize;
    api.window.display_size = DisplaySize;
    api.window.primary_display_size = DisplaySize;
    api.window.surface_coords = SurfaceCoords;
    api.window.set_fullscreen = SetFullscreen;
    api.window.get_fullscreen = Fullscreen;
    api.window.is_fullscreen = Fullscreen;
    api.window.set_vsync = SetVsync;
    api.window.set_present_filter = SetPresentFilter;
    api.window.set_relative_mouse = SetRelativeMouse;
    api.window.set_mouse_grab = SetMouseGrab;
    api.window.present = Present;
    api.window.set_surface = SetSurface;
    api.window.surface = Surface;
    api.window.drawable_size = DrawableSize;
    api.window.gpu_renderer = NoGpuRenderer;
    api.gl.create_context = NoGL;
    api.gl.destroy_context = NoGLAction;
    api.gl.make_current = NoGL;
    api.gl.proc_address = NoGLProc;
    api.gl.swap = NoGLAction;
    api.gl.set_swap_interval = NoGLInterval;
    api.input.keyboard_state = Keyboard;
    api.input.keycode = Keycode;
    api.input.scancode_name = ScancodeName;
    api.input.modifiers = Modifiers;
    api.input.text_input = TextInput;
    api.input.cursor_visible = CursorVisible;
    api.input.init_gamepads = InitGamepads;
    api.input.shutdown_gamepads = ShutdownGamepads;
    api.input.gamepads = Gamepads;
    api.input.open_gamepad = OpenGamepad;
    api.input.close_gamepad = CloseGamepad;
    api.input.gamepad_name = GamepadName;
    api.input.gamepad_button = GamepadButton;
    api.input.gamepad_axis = GamepadAxis;
    api.host.base_path = BasePath;
    api.host.current_directory = CurrentDirectory;
    api.host.pref_path = Preferences;
    api.host.home_path = HomePath;
    api.host.create_directory = CreateDirectory;
    api.host.remove_path = RemovePath;
    api.host.message_box = MessageBox;
    api.host.begin_folder_dialog = BeginFolderDialog;
    api.host.poll_folder_dialog = PollFolderDialog;
    api.host.end_folder_dialog = EndFolderDialog;
    api.host.set_clipboard = SetClipboard;
    api.host.get_clipboard = GetClipboard;
    api.host.free_memory = free;
    return api;
}
} // namespace

extern "C" const PlatformInterface g_platform = Interface();