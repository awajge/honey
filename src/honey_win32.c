#ifndef UNICODE
#define UNICODE
#endif

#define WIN32_LEAN_AND_MEAN
#define _WIN32_WINNT 0x0A00

#include "honey_win32.h"
#include "internal.h"

#include <stddef.h>
#include <windows.h>

#define HNY_WC_NAME  L"hny_window_class"

struct hny_icon_t {
    HICON hicon;
};

struct hny_cursor_t {
    HCURSOR hcursor;
};

struct hny_window_t {
    HWND hwnd;
    hny_window_callback_fn_t callback;
    hny_cursor_t* cur;
};

// ===== internal
typedef HRESULT (WINAPI *DwmSetWindowAttribute_fn_t)(HWND, DWORD, LPCVOID, DWORD);

typedef BOOL    (WINAPI *SetProcessDpiAwarenessContext_fn_t)(DPI_AWARENESS_CONTEXT);
typedef HRESULT (WINAPI *SetProcessDpiAwareness_fn_t)(int);
typedef BOOL    (WINAPI *SetProcessDpiAware_fn_t)(void);

typedef BOOL (WINAPI *AdjustWindowRectExForDpi_fn_t)(LPRECT, DWORD, BOOL, DWORD, UINT);
typedef UINT (WINAPI *GetDpiForWindow_fn_t)(HWND);

static BOOL WINAPI fall_AdjustWindowRectExForDpi(LPRECT rect, DWORD style, BOOL menu, DWORD exstyle, UINT dpi) {
    (void) dpi;
    return AdjustWindowRectEx(rect, style, menu, exstyle);
}

static UINT WINAPI fall_getDpiForWindow(HWND hwnd) {
    (void) hwnd;
    return 96;
}

static DwmSetWindowAttribute_fn_t fp_DwmSetWindowAttribute = NULL;
static AdjustWindowRectExForDpi_fn_t fp_AdjustWindowRectExForDpi = fall_AdjustWindowRectExForDpi;
static GetDpiForWindow_fn_t fp_GetDpiForWindow = fall_getDpiForWindow;

static inline wchar* char_to_wchar(const char* str) {
    if (!str) return NULL;

    int num = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, str, -1, NULL, 0);
    if (!num) return NULL;

    wchar* wstr = malloc((size_t) num * sizeof *wstr);
    if (!wstr) return NULL;

    return MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, str, -1, wstr, num) ? wstr : (free(wstr), NULL);
}

static inline float dpi_to_scale(UINT dpi) {
    return (float) dpi / 96.0f;
}

static inline bool vec2_ge(hny_vec2_t vec2, int i) {
    return vec2.x >= i && vec2.y >= i;
}

static inline void set_dpi_awareness(void) {
    HMODULE user32 = GetModuleHandleW(L"user32.dll");
    if (!user32) return;

    AdjustWindowRectExForDpi_fn_t AWREFD =
        (AdjustWindowRectExForDpi_fn_t) (void (*)(void)) GetProcAddress(user32, "AdjustWindowRectExForDpi");
    GetDpiForWindow_fn_t GDFW =
        (GetDpiForWindow_fn_t) (void (*)(void)) GetProcAddress(user32, "GetDpiForWindow");

    if (AWREFD && GDFW) {
        fp_AdjustWindowRectExForDpi = AWREFD;
        fp_GetDpiForWindow = GDFW;
    }
    
    // setting dpi awareness: win10 1607/1703+ v2/v1
    SetProcessDpiAwarenessContext_fn_t set_context_fn =
        (SetProcessDpiAwarenessContext_fn_t) (void (*)(void)) GetProcAddress(user32, "SetProcessDpiAwarenessContext");
    if (set_context_fn) {
        // check for v2/1 - access denied means the version has already been set
        if (set_context_fn(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2)) return;
        if (GetLastError() == ERROR_ACCESS_DENIED)                      return;
        if (set_context_fn(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE))    return;
        if (GetLastError() == ERROR_ACCESS_DENIED)                      return;
    }

    // win8.1+
    HMODULE shcore = LoadLibraryExW(L"shcore.dll", NULL, LOAD_LIBRARY_SEARCH_SYSTEM32);
    if (shcore) {
        SetProcessDpiAwareness_fn_t set_awareness_fn =
            (SetProcessDpiAwareness_fn_t) (void (*)(void)) GetProcAddress(shcore, "SetProcessDpiAwareness");
        // 2 = PROCESS_PER_MONITOR_DPI_AWARE
        HRESULT result = set_awareness_fn ? set_awareness_fn(2) : E_FAIL;
        FreeLibrary(shcore);
        if (SUCCEEDED(result) || result == E_ACCESSDENIED) return;
    }

    // vista+
    SetProcessDpiAware_fn_t set_aware =
        (SetProcessDpiAware_fn_t) (void (*)(void)) GetProcAddress(user32, "SetProcessDPIAware");
    if (set_aware) set_aware();
    
    // older, unaware
}

static LRESULT CALLBACK winproc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    hny_window_t* window = (hny_window_t*) GetWindowLongPtrW(hwnd, GWLP_USERDATA);

    // === default window behavior
    if (window) switch (msg) {
        case WM_NCDESTROY: {
            window->hwnd = NULL;
            SetWindowLongPtrW(hwnd, GWLP_USERDATA, 0);
            return 0;
        }

        case WM_SETCURSOR: {
            if (LOWORD(lParam) == HTCLIENT)  {
                SetCursor(window->cur ? window->cur->hcursor : LoadCursorW(NULL, IDC_ARROW));
                return TRUE;
            }
            break;
        }
        
        case WM_PAINT: {
            ValidateRect(hwnd, NULL);
            return 0;
        }

        case WM_ERASEBKGND: {
            return 1;
        }
    }

    if (window && window->callback) switch (msg) {
        case WM_DESTROY: {
            window->callback(window, &(hny_event_t) {
                .type = HNY_EVENT_DESTROY
            });
            return 0;
        }

        case WM_CLOSE: {
            window->callback(window, &(hny_event_t) {
                .type = HNY_EVENT_CLOSE
            });
            return 0;
        }

        case WM_SIZE: {
            if (wParam == SIZE_MINIMIZED) return 0;
            window->callback(window, &(hny_event_t) {
                .type = HNY_EVENT_POSTRESIZE,
                .u.vec2 = {
                    .x = LOWORD(lParam),
                    .y = HIWORD(lParam)
                }
            });
            return 0;
        }

        case WM_SETFOCUS: {
            window->callback(window, &(hny_event_t) {
                .type = HNY_EVENT_FOCUS,
            });
            return 0;
        }

        case WM_KILLFOCUS: {
            window->callback(window, &(hny_event_t) {
                .type = HNY_EVENT_UNFOCUS,
            });
            return 0;
        }

        case WM_SYSKEYDOWN:
        case WM_KEYDOWN:
        case WM_SYSKEYUP:
        case WM_KEYUP: {
            int scancode = HIWORD(lParam) & (KF_EXTENDED | 0xFF);
            if (!(scancode & 0xFF))
                scancode |= (int) MapVirtualKeyW((UINT) wParam, MAPVK_VK_TO_VSC);

            if (scancode == 0x54)  scancode = 0x0137; // alt+prtsc = prtsc
            if (scancode == 0x146) scancode = 0x0045; // legacy pause 
            if (scancode == 0x136) scancode = 0x0036; // cjk ime extended rshift bit

            window->callback(window, &(hny_event_t) {
                .type = HNY_EVENT_KEY,
                .u.key_info = {
                    .key = (hny_key_t) scancode,
                    .action = HIWORD(lParam) & KF_UP
                        ? HNY_INPUT_ACTION_RELEASE
                        : HIWORD(lParam) & KF_REPEAT ? HNY_INPUT_ACTION_REPEAT : HNY_INPUT_ACTION_PRESS
                }
            });
            return 0;
        }

        case WM_MOUSEMOVE: { // cursor move, pixels
            POINTS p = MAKEPOINTS(lParam);
            window->callback(window, &(hny_event_t) {
                .type = HNY_EVENT_MOUSE_MOVE,
                .u.vec2 = {
                    .x = p.x,
                    .y = p.y
                }
            });
            return 0;
        }

        case WM_INPUT: { // mouse hardware move, not pixels
            RAWMOUSE m; RAWINPUT ri; UINT size = sizeof ri;
            if (GetRawInputData((HRAWINPUT) lParam, RID_INPUT, &ri, &size, sizeof(RAWINPUTHEADER)) == (UINT) -1) break;
            if (ri.header.dwType != RIM_TYPEMOUSE || (m = ri.data.mouse).usFlags & MOUSE_MOVE_ABSOLUTE) break;
            if (!m.lLastX && !m.lLastY) break;  
            window->callback(window, &(hny_event_t) {
                .type = HNY_EVENT_MOUSE_DELTA,
                .u.vec2 = {
                    .x = m.lLastX,
                    .y = m.lLastY
                }
            });
            return 0;
        }

        case WM_LBUTTONDOWN:
        case WM_RBUTTONDOWN:
        case WM_MBUTTONDOWN:
        case WM_XBUTTONDOWN:
        case WM_LBUTTONUP:
        case WM_RBUTTONUP:
        case WM_MBUTTONUP:
        case WM_XBUTTONUP: {
            hny_mouse_button_t button = HNY_MOUSE_BUTTON_LEFT;

            switch (msg) {
                case WM_LBUTTONDOWN:
                case WM_LBUTTONUP:
                    break;
                case WM_RBUTTONDOWN:
                case WM_RBUTTONUP:
                    button = HNY_MOUSE_BUTTON_RIGHT;
                    break;
                case WM_MBUTTONDOWN:
                case WM_MBUTTONUP:
                    button = HNY_MOUSE_BUTTON_MIDDLE;
                    break;
                case WM_XBUTTONDOWN:
                case WM_XBUTTONUP:
                    button = GET_XBUTTON_WPARAM(wParam) == XBUTTON1
                        ? HNY_MOUSE_BUTTON_X1
                        : HNY_MOUSE_BUTTON_X2;
                    break;
            }

            window->callback(window, &(hny_event_t) {
                .type = HNY_EVENT_MOUSE_BUTTON,
                .u.button_info = {
                    .button = button,
                    .action = (msg == WM_LBUTTONDOWN || msg == WM_RBUTTONDOWN || msg == WM_MBUTTONDOWN || msg == WM_XBUTTONDOWN)
                        ? HNY_INPUT_ACTION_PRESS
                        : HNY_INPUT_ACTION_RELEASE
                }
            });
            return button == HNY_MOUSE_BUTTON_X1 || button == HNY_MOUSE_BUTTON_X2 ? TRUE : 0;
        }

        case WM_MOUSEWHEEL:
        case WM_MOUSEHWHEEL: {
            const float delta = GET_WHEEL_DELTA_WPARAM(wParam) / (float) WHEEL_DELTA;
            const bool vert = msg == WM_MOUSEWHEEL;
            window->callback(window, &(hny_event_t) {
                .type = HNY_EVENT_MOUSE_WHEEL,
                .u.wheel_info = {
                    .x = vert ? 0.0f : delta,
                    .y = vert ? delta : 0.0f
                }
            });
            return 0;
        }
    
        case WM_SIZING: {
            RECT f = {0}, *r = (RECT*) lParam;
            fp_AdjustWindowRectExForDpi(
                &f,
                (DWORD) GetWindowLongPtrW(hwnd, GWL_STYLE), FALSE,
                (DWORD) GetWindowLongPtrW(hwnd, GWL_EXSTYLE), fp_GetDpiForWindow(hwnd)
            );

            hny_event_t e = {
                .type = HNY_EVENT_USERRESIZE,
                .u.rect = {
                    .tl = { .x = r->left   - f.left,  .y = r->top    - f.top },
                    .br = { .x = r->right  - f.right, .y = r->bottom - f.bottom }
                }
            };
            window->callback(window, &e);

            r->left   = e.u.rect.tl.x + f.left;
            r->top    = e.u.rect.tl.y + f.top;
            r->right  = e.u.rect.br.x + f.right;
            r->bottom = e.u.rect.br.y + f.bottom;
            return TRUE;
        }
    }

    return DefWindowProcW(hwnd, msg, wParam, lParam);
}

// ===== implementation

// === icon
hny_icon_t* hny_icon_create(const char* path, hny_vec2_t size) {
    hny_icon_t* icon = malloc(sizeof(*icon));
    if (!icon) return NULL;

    wchar* wpath = char_to_wchar(path);
    if (path && !wpath) return free(icon), NULL;
    if (!path) return *icon = (hny_icon_t) { .hicon = NULL }, icon;

    *icon = (hny_icon_t) {
        .hicon = (HICON) LoadImageW(
            NULL,
            wpath,
            IMAGE_ICON,
            vec2_ge(size, 1) ? size.x : 0,
            vec2_ge(size, 1) ? size.y : 0,
            LR_LOADFROMFILE | (vec2_ge(size, 1) ? 0 : LR_DEFAULTSIZE)
        ),
    };
    free(wpath);
    return icon->hicon ? icon : (free(icon), NULL);
}

void hny_window_set_icon(hny_window_t* window, const hny_icon_t* icon, hny_icon_type_t type) {
    if (!hny_window_valid(window)) return;
    switch (type) {
        case HNY_ICON_SMALL: SendMessageW(window->hwnd, WM_SETICON, ICON_SMALL, (LPARAM) (icon ? icon->hicon : NULL)); break;
        case HNY_ICON_BIG:   SendMessageW(window->hwnd, WM_SETICON, ICON_BIG,   (LPARAM) (icon ? icon->hicon : NULL)); break;
    }
}

void hny_icon_free(hny_icon_t* icon) {
    if (icon) DestroyIcon(icon->hicon), free(icon);
}

// === cursor
hny_cursor_t* hny_cursor_create(const char* path, hny_vec2_t size) {
    hny_cursor_t* cursor = malloc(sizeof(*cursor));
    if (!cursor) return NULL;

    wchar* wpath = char_to_wchar(path);
    if (path && !wpath) return free(cursor), NULL;
    if (!path) return *cursor = (hny_cursor_t) { .hcursor = NULL }, cursor;

    *cursor = (hny_cursor_t) {
        .hcursor = (HCURSOR) LoadImageW(
            NULL,
            wpath,
            IMAGE_CURSOR,
            vec2_ge(size, 1) ? size.x : 0,
            vec2_ge(size, 1) ? size.y : 0,
            LR_LOADFROMFILE | (vec2_ge(size, 1) ? 0 : LR_DEFAULTSIZE)
        )
    };
    free(wpath);
    return cursor->hcursor ? cursor : (free(cursor), NULL);
}

void hny_window_set_cursor(hny_window_t* window, hny_cursor_t* cur) {
    if (!hny_window_valid(window)) return;
    
    window->cur = cur;
    POINT p; if (!GetCursorPos(&p) || WindowFromPoint(p) != window->hwnd) return;
    SendMessageW( // send cursor event w/ hit test results
        window->hwnd,
        WM_SETCURSOR,
        (WPARAM) window->hwnd,
        MAKELPARAM(SendMessageW(window->hwnd, WM_NCHITTEST, 0, MAKELPARAM(p.x, p.y)), WM_MOUSEMOVE)
    );
}

void hny_cursor_free(hny_cursor_t* cur) {
    if (cur) DestroyCursor(cur->hcursor), free(cur);
}

// === window
bool hny_win32_init(void) {
    // load dwapi for window corner rounding
    HMODULE dwmapi = LoadLibraryExW(L"dwmapi.dll", NULL, LOAD_LIBRARY_SEARCH_SYSTEM32);
    if (dwmapi)
        fp_DwmSetWindowAttribute = (DwmSetWindowAttribute_fn_t) (void (*)(void)) GetProcAddress(dwmapi, "DwmSetWindowAttribute");

    set_dpi_awareness();

#ifdef HNY_WIN32_REGISTER_RAW_INPUT_DEVICE
    RAWINPUTDEVICE rid = {
        .usUsagePage = 0x01,
        .usUsage     = 0x02,
        .dwFlags     = 0,
    };
    if (!RegisterRawInputDevices(&rid, 1, sizeof rid)) return false;
#endif

    WNDCLASSEXW wc = {
        .lpszClassName  = HNY_WC_NAME,
        .lpfnWndProc    = winproc,
        .hInstance      = GetModuleHandleW(NULL),
        .cbSize         = sizeof wc
    };

    return RegisterClassExW(&wc);
}

hny_window_t* hny_window_create(hny_vec2_t off, hny_vec2_t size) {
    hny_window_t* window = calloc(1, sizeof(*window));
    if (!window) return NULL;
    if (size.x <= 0 || size.y <= 0) return NULL;

    DWORD exstyle = 0, style = WS_OVERLAPPEDWINDOW;
    
    HWND hwnd = CreateWindowExW(
        exstyle,
        HNY_WC_NAME,
        NULL,
        style,
        0,
        0,
        0,
        0,
        NULL, NULL,
        GetModuleHandleW(NULL),
        NULL
    ); if (!hwnd) return free(window), NULL;

    SetWindowPos(hwnd, NULL, off.x, off.y, 0, 0, SWP_NOZORDER | SWP_NOACTIVATE | SWP_NOSIZE);
    RECT rect = {.left = 0, .top = 0, .right = size.x, .bottom = size.y};
    fp_AdjustWindowRectExForDpi(&rect, style, FALSE, exstyle, fp_GetDpiForWindow(hwnd));
    SetWindowPos(
        hwnd,
        NULL,
        off.x + rect.left,
        off.y + rect.top,
        rect.right - rect.left,
        rect.bottom - rect.top,
        SWP_NOZORDER | SWP_NOACTIVATE
    );

    return window->hwnd = hwnd, SetWindowLongPtrW(window->hwnd, GWLP_USERDATA, (LONG_PTR) window), window; 
}

void hny_window_set_title(hny_window_t* window, const char* name) {
    if (!hny_window_valid(window)) return;

    wchar* wname = char_to_wchar(name);
    if (name && !wname) return;

    SetWindowTextW(window->hwnd, wname);
    free(wname);
}

void hny_window_hide(hny_window_t* window) {
    if (hny_window_valid(window)) ShowWindow(window->hwnd, SW_HIDE);
}

void hny_window_show(hny_window_t* window) {
    if (hny_window_valid(window)) ShowWindow(window->hwnd, SW_SHOW);
}

void hny_window_set_visible(hny_window_t* window, bool vis) {
    if (hny_window_valid(window)) ShowWindow(window->hwnd, vis ? SW_SHOW : SW_HIDE);
}

bool hny_window_visible(const hny_window_t* window) {
    return hny_window_valid(window) && IsWindowVisible(window->hwnd);
}

void hny_window_set_state(hny_window_t* window, hny_window_state_t state) {
    if (!hny_window_valid(window)) return;
    switch (state) {
        case HNY_WINDOW_STATE_MAXIMIZE: ShowWindow(window->hwnd, SW_MAXIMIZE); break;
        case HNY_WINDOW_STATE_MINIMIZE: ShowWindow(window->hwnd, SW_MINIMIZE); break;
        case HNY_WINDOW_STATE_RESTORE:  ShowWindow(window->hwnd, SW_RESTORE);  break;
    }
}

float hny_window_dpi_scale(const hny_window_t* window) {
    return hny_window_valid(window) ? dpi_to_scale(fp_GetDpiForWindow(window->hwnd)) : 0.0f;
}

bool hny_window_rect(const hny_window_t* window, hny_rect_t* out) {
    if (!hny_window_valid(window) || !out || IsIconic(window->hwnd)) return false;

    RECT r; 
    if (!GetClientRect(window->hwnd, &r)) return false;

    POINT tl = { .x = r.left,  .y = r.top };
    POINT br = { .x = r.right, .y = r.bottom };
    if (!ClientToScreen(window->hwnd, &tl) || !ClientToScreen(window->hwnd, &br)) return false;
    
    return *out = (hny_rect_t) {
        .tl = { .x = tl.x, .y = tl.y },
        .br = { .x = br.x, .y = br.y }
    }, true;
}

void hny_window_set_rect(hny_window_t* window, hny_rect_t rect) {
    if (!hny_window_valid(window)) return;

    RECT r = { .left = rect.tl.x, .top = rect.tl.y, .right = rect.br.x, .bottom = rect.br.y };
    fp_AdjustWindowRectExForDpi(
        &r,
        (DWORD) GetWindowLongPtrW(window->hwnd, GWL_STYLE), FALSE,
        (DWORD) GetWindowLongPtrW(window->hwnd, GWL_EXSTYLE), fp_GetDpiForWindow(window->hwnd)
    );

    SetWindowPos(window->hwnd, NULL, r.left, r.top, r.right - r.left, r.bottom - r.top, SWP_NOZORDER | SWP_NOACTIVATE);
}

bool hny_window_destroy(hny_window_t* window) {
    if (hny_window_valid(window)) DestroyWindow(window->hwnd);
    return !hny_window_valid(window);
}

bool hny_window_free(hny_window_t* window) {
    return hny_window_destroy(window) ? free(window), true : false;
}

bool hny_window_valid(const hny_window_t* window) {
    return window && window->hwnd;
}

void hny_window_set_callback(hny_window_t* window, hny_window_callback_fn_t callback) {
    if (hny_window_valid(window)) window->callback = callback;
}

bool hny_cursor_pos(const hny_window_t* window, hny_vec2_t* out) {
    POINT p;
    if (!hny_window_valid(window)) return false;
    if (!out || !GetCursorPos(&p) || !ScreenToClient(window->hwnd, &p)) return false;
    return *out = (hny_vec2_t) {
        .x = p.x,
        .y = p.y
    }, true;
}

void* hny_window_hwnd(const hny_window_t* window) {
    return window ? window->hwnd : NULL;
}

void hny_window_set_corner(hny_window_t* window, hny_window_corner_type_t type) {
    // 33 is DWMWA_WINDOW_CORNER_PREFERENCE
    if (hny_window_valid(window) && fp_DwmSetWindowAttribute)
        fp_DwmSetWindowAttribute(window->hwnd, 33, &type, sizeof(type));
}

void hny_dispatch_events(void) {
    MSG msg;
    while (PeekMessageW(&msg, NULL, 0, 0, PM_REMOVE)) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
}