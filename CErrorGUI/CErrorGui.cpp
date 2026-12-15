#define UNICODE
#define _UNICODE
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX

#include <windows.h>
#include <commdlg.h>
#include <shellapi.h>

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>


#pragma comment(lib, "comdlg32.lib")
#pragma comment(lib, "shell32.lib")

#define ID_EDITOR 201
#define ID_RESULT 202

#define ID_RUN 101
#define ID_SAVE 103
#define ID_GIT 104
#define ID_FONT 105
#define ID_THEME 106
#define ID_TAB_RESULT 107
#define ID_TAB_ERROR 108
#define ID_TAB_ADD 110
#define ID_COPY 111
#define ID_START 601
#define ID_EXPLAIN 602
#define ID_BACK 603

#define ID_FILE_BASE 300
#define ID_TAB_CLOSE_BASE 400

#define ID_RENAME_EDIT 501
#define ID_RENAME_OK 502
#define ID_RENAME_CANCEL 503

#define MAX_FILES 24
#define MAX_CODE 100000
#define VISIBLE_TABS 5

typedef struct {
    wchar_t name[MAX_PATH];
    wchar_t path[MAX_PATH];
    wchar_t* code;
    BOOL dirty;
} CodeFile;

static CodeFile files[MAX_FILES];

static int fileCount = 0;
static int activeFile = 0;
static int firstVisible = 0;
static int nextNumber = 1;

static BOOL loadingEditor = FALSE;

static HWND hMain = NULL;
static HWND hEditor = NULL;
static HWND hResult = NULL;
static HWND hFont = NULL;
static HWND hTheme = NULL;
static HWND hRun = NULL;
static HWND hSave = NULL;
static HWND hGit = NULL;
static HWND hCopy = NULL;
static HWND hTabAdd = NULL;
static HWND hTabResult = NULL;
static HWND hTabError = NULL;

static HWND hFileTabs[VISIBLE_TABS];
static HWND hTabClose[VISIBLE_TABS];

static HWND hLabelCode = NULL;
static HWND hLabelResult = NULL;
static HWND hLabelFont = NULL;
static HWND hLabelTheme = NULL;
static HWND hStart = NULL;
static HWND hExplain = NULL;
static HWND hBack = NULL;
static HWND hMenuTitle = NULL;
static HWND hExplainText = NULL;

static int currentPage = 0;

static HWND hRenameWindow = NULL;
static HWND hRenameEdit = NULL;

static HFONT hUIFont = NULL;
static HFONT hCodeFont = NULL;

static HBRUSH hBackground = NULL;
static HBRUSH hEditBackground = NULL;

static int fontSize = 14;
static int themeMode = 0;
static int currentTab = 0;

static wchar_t resultText[8192] = L"";
static wchar_t errorText[8192] = L"";

static COLORREF bgColor;
static COLORREF textColor;
static COLORREF editColor;

/* =========================================================
   UTF-8 TO WIDE
   ========================================================= */

static void Utf8ToWide(const char* src, wchar_t* dst, int capacity) {
    if (!dst || capacity <= 0)
        return;

    dst[0] = L'\0';

    if (!src)
        return;

    if (!MultiByteToWideChar(CP_UTF8, 0, src, -1, dst, capacity)) {
        dst[0] = L'\0';
    }

    dst[capacity - 1] = L'\0';
}

/* =========================================================
   WIDE TO UTF-8
   ========================================================= */

static char* WideToUtf8Alloc(const wchar_t* src) {
    if (!src)
        return NULL;

    int bytes = WideCharToMultiByte(CP_UTF8, 0, src, -1, NULL, 0, NULL, NULL);

    if (bytes <= 0)
        return NULL;

    char* dst = (char*)malloc((size_t)bytes);

    if (!dst)
        return NULL;

    if (!WideCharToMultiByte(CP_UTF8, 0, src, -1, dst, bytes, NULL, NULL)) {
        free(dst);
        return NULL;
    }

    return dst;
}

/* =========================================================
   ADD CONTROL
   ========================================================= */

static HWND AddControl(const wchar_t* type, const wchar_t* text, DWORD style, int id) {
    return CreateWindowExW(0, type, text, WS_CHILD | WS_VISIBLE | style, 0, 0, 100, 30, hMain,
        (HMENU)(INT_PTR)id, GetModuleHandleW(NULL), NULL);
}

/* =========================================================
   MOVE CONTROL
   ========================================================= */

static void Move(HWND h, int x, int y, int w, int height) {
    if (!h)
        return;

    if (w < 1)
        w = 1;

    if (height < 1)
        height = 1;

    MoveWindow(h, x, y, w, height, TRUE);
}

/* =========================================================
   READ EDITOR
   ========================================================= */

static wchar_t* ReadEditor(void) {
    int length = GetWindowTextLengthW(hEditor);

    wchar_t* text = (wchar_t*)calloc((size_t)length + 1, sizeof(wchar_t));

    if (!text)
        return NULL;

    GetWindowTextW(hEditor, text, length + 1);

    return text;
}

/* =========================================================
   REMEMBER CURRENT FILE
   ========================================================= */

static void RememberEditor(void) {
    if (fileCount <= 0 || loadingEditor)
        return;

    if (activeFile < 0 || activeFile >= fileCount)
        return;

    wchar_t* text = ReadEditor();

    if (!text)
        return;

    free(files[activeFile].code);

    files[activeFile].code = text;
}

/* =========================================================
   UPDATE FILE TABS
   ========================================================= */

static void UpdateTabButtons(void) {
    if (fileCount <= 0) {
        for (int i = 0; i < VISIBLE_TABS; i++) {
            ShowWindow(hFileTabs[i], SW_HIDE);
            ShowWindow(hTabClose[i], SW_HIDE);
        }

        return;
    }

    if (activeFile < firstVisible)
        firstVisible = activeFile;

    if (activeFile >= firstVisible + VISIBLE_TABS)
        firstVisible = activeFile - VISIBLE_TABS + 1;

    if (firstVisible < 0)
        firstVisible = 0;

    for (int i = 0; i < VISIBLE_TABS; i++) {
        int index = firstVisible + i;

        if (index < fileCount) {
            wchar_t label[MAX_PATH + 8];

            swprintf_s(label, MAX_PATH + 8, L"%ls%ls", files[index].name,
                files[index].dirty ? L" *" : L"");

            SetWindowTextW(hFileTabs[i], label);

            SetWindowTextW(hTabClose[i], L"\u00D7");

            ShowWindow(hFileTabs[i], SW_SHOW);

            ShowWindow(hTabClose[i], SW_SHOW);
        }
        else {
            ShowWindow(hFileTabs[i], SW_HIDE);

            ShowWindow(hTabClose[i], SW_HIDE);
        }
    }
}

/* =========================================================
   SWITCH FILE
   ========================================================= */

static void SwitchFile(int index) {
    if (index < 0 || index >= fileCount)
        return;

    if (index == activeFile)
        return;

    RememberEditor();

    activeFile = index;

    loadingEditor = TRUE;

    SetWindowTextW(hEditor, files[index].code ? files[index].code : L"");

    loadingEditor = FALSE;

    UpdateTabButtons();
}

/* =========================================================
   NEW FILE
   ========================================================= */

static void AddNewFile(void) {
    if (fileCount >= MAX_FILES) {
        MessageBoxW(hMain, L"\u30d5\u30a1\u30a4\u30eb\u6570\u306e\u4e0a\u9650\u3067\u3059\u3002",
            L"\u304a\u77e5\u3089\u305b", MB_OK | MB_ICONINFORMATION);

        return;
    }

    wchar_t* emptyCode = (wchar_t*)calloc(1, sizeof(wchar_t));

    if (!emptyCode)
        return;

    if (fileCount > 0)
        RememberEditor();

    int index = fileCount;

    wchar_t newName[MAX_PATH];

    BOOL duplicate;

    do {
        duplicate = FALSE;

        swprintf_s(newName, MAX_PATH, L"new%d.c", nextNumber++);

        for (int i = 0; i < fileCount; i++) {
            if (_wcsicmp(files[i].name, newName) == 0) {
                duplicate = TRUE;
                break;
            }
        }

    } while (duplicate);

    wcscpy_s(files[index].name, MAX_PATH, newName);

    files[index].path[0] = L'\0';
    files[index].code = emptyCode;
    files[index].dirty = FALSE;

    fileCount++;
    activeFile = index;

    loadingEditor = TRUE;

    SetWindowTextW(hEditor, L"");

    loadingEditor = FALSE;

    UpdateTabButtons();
}

/* =========================================================
   CLOSE FILE TAB
   ========================================================= */

static void CloseFileTab(int index) {
    if (index < 0 || index >= fileCount)
        return;

    wchar_t message[MAX_PATH + 100];

    swprintf_s(message, MAX_PATH + 100,
        L"%ls \u306e\u30bf\u30d6\u3092\u524a\u9664\u3057\u307e\u3059\u304b\uff1f",
        files[index].name);

    int answer =
        MessageBoxW(hMain, message, L"\u524a\u9664\u306e\u78ba\u8a8d", MB_YESNO | MB_ICONQUESTION);

    if (answer != IDYES)
        return;

    RememberEditor();

    int oldActive = activeFile;

    free(files[index].code);
    files[index].code = NULL;

    for (int i = index; i < fileCount - 1; i++) {
        files[i] = files[i + 1];
    }

    fileCount--;

    memset(&files[fileCount], 0, sizeof(CodeFile));

    if (fileCount == 0) {
        activeFile = 0;
        firstVisible = 0;

        loadingEditor = TRUE;

        SetWindowTextW(hEditor, L"");

        loadingEditor = FALSE;

        AddNewFile();
        return;
    }

    if (oldActive > index) {
        activeFile = oldActive - 1;
    }
    else if (oldActive == index) {
        if (index >= fileCount)
            activeFile = fileCount - 1;
        else
            activeFile = index;
    }
    else {
        activeFile = oldActive;
    }

    if (firstVisible >= fileCount)
        firstVisible = fileCount - 1;

    if (firstVisible < 0)
        firstVisible = 0;

    loadingEditor = TRUE;

    SetWindowTextW(hEditor, files[activeFile].code ? files[activeFile].code : L"");

    loadingEditor = FALSE;

    UpdateTabButtons();
}
static void ShowPage(int page) {
    currentPage = page;

    HWND editorControls[] = {
        hEditor, hResult, hFont, hTheme,
        hRun, hSave, hGit, hCopy,
        hTabAdd, hTabResult, hTabError,
        hLabelCode, hLabelResult,
        hLabelFont, hLabelTheme
    };

    int count = sizeof(editorControls)
        / sizeof(editorControls[0]);

    for (int i = 0; i < count; i++) {
        ShowWindow(editorControls[i],
            page == 1 ? SW_SHOW : SW_HIDE);
    }

    for (int i = 0; i < VISIBLE_TABS; i++) {
        ShowWindow(hFileTabs[i], SW_HIDE);
        ShowWindow(hTabClose[i], SW_HIDE);
    }

    if (page == 1) {
        UpdateTabButtons();
    }

    ShowWindow(hMenuTitle,
        page == 0 ? SW_SHOW : SW_HIDE);

    ShowWindow(hStart,
        page == 0 ? SW_SHOW : SW_HIDE);

    ShowWindow(hExplain,
        page == 0 ? SW_SHOW : SW_HIDE);

    ShowWindow(hExplainText,
        page == 2 ? SW_SHOW : SW_HIDE);

    ShowWindow(hBack,
        page != 0 ? SW_SHOW : SW_HIDE);

    InvalidateRect(hMain, NULL, TRUE);
}
/* =========================================================
   RESPONSIVE LAYOUT
   ========================================================= */

static void UpdateLayout(void) {
    if (!hMain)
        return;

    RECT rc;

    GetClientRect(hMain, &rc);

    int W = rc.right - rc.left;
    int H = rc.bottom - rc.top;
    // Main Menu Layout
    Move(hMenuTitle, (W - 400) / 2,
        H / 2 - 150, 400, 50);

    Move(hStart, (W - 220) / 2,
        H / 2 - 60, 220, 55);

    Move(hExplain, (W - 220) / 2,
        H / 2 + 15, 220, 55);

    // Explain Page Layout
    Move(hExplainText, 40, 30,
        W - 80, H - 110);

    // Back Button
    Move(hBack, (W - 100) / 2,
        H - 58, 100, 38);

    int margin = 18;
    int gap = 16;
     
    int contentW = W - margin * 2;
    int columnW = (contentW - gap) / 2;

    int leftX = margin;
    int rightX = margin + columnW + gap;

    Move(hLabelFont, leftX, 20, 115, 30);

    Move(hFont, leftX + 120, 15, 110, 200);

    Move(hLabelTheme, rightX, 20, 110, 30);

    Move(hTheme, rightX + 115, 15, columnW - 115, 200);

    Move(hLabelCode, leftX, 75, columnW, 30);

    Move(hLabelResult, rightX, 75, columnW, 30);

    int tabY = 112;

    /*
       TAB LAYOUT

       Reserve 70 pixels for Copy.
       Reserve 34 pixels for Add.
       Remaining width is used by file tabs.

       This prevents overlapping.
    */

    int copyW = 70;
    int addW = 34;
    int spacing = 6;

    int tabAreaW = columnW - copyW - addW - spacing * 2;

    if (tabAreaW < 100)
        tabAreaW = 100;

    int tabW = tabAreaW / VISIBLE_TABS;

    int closeW = 20;

    for (int i = 0; i < VISIBLE_TABS; i++) {
        int x = leftX + i * tabW;

        int fileButtonW = tabW - closeW;

        if (fileButtonW < 1)
            fileButtonW = 1;

        Move(hFileTabs[i], x, tabY, fileButtonW, 32);

        Move(hTabClose[i], x + fileButtonW, tabY, closeW, 32);
    }

    Move(hTabAdd, leftX + tabAreaW + spacing, tabY, addW, 32);

    /*
       COPY BUTTON
       Original function unchanged.
       Right side of code column.
    */

    Move(hCopy, leftX + columnW - copyW, tabY, copyW, 32);

    Move(hTabResult, rightX, tabY, 100, 32);

    Move(hTabError, rightX + 110, tabY, 100, 32);

    int editorY = 150;

    int bottomButtonY = H - 58;

    int editorHeight = bottomButtonY - editorY - 12;

    if (editorHeight < 60)
        editorHeight = 60;

    Move(hEditor, leftX, editorY, columnW, editorHeight);

    Move(hResult, rightX, editorY, columnW, editorHeight);

    Move(hSave, leftX, bottomButtonY, 110, 38);

    Move(hGit, leftX + 120, bottomButtonY, 155, 38);

    Move(hRun, rightX + columnW - 130, bottomButtonY, 130, 38);
}

/* =========================================================
   FONT
   ========================================================= */

static void UpdateFonts(void) {
    HFONT newUI =
        CreateFontW(-16, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE, DEFAULT_CHARSET, OUT_DEFAULT_PRECIS,
            CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY, DEFAULT_PITCH, L"Yu Gothic UI");

    HFONT newCode = CreateFontW(-MulDiv(fontSize, 96, 72), 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
        DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
        CLEARTYPE_QUALITY, FIXED_PITCH, L"Consolas");

    HWND controls[] = { hRun,        hSave,     hGit,       hCopy,        hTabAdd,
                       hTabResult,  hTabError, hLabelCode, hLabelResult, hLabelFont,
                       hLabelTheme, hFont,     hTheme };

    int count = (int)(sizeof(controls) / sizeof(controls[0]));

    for (int i = 0; i < count; i++) {
        if (controls[i]) {
            SendMessageW(controls[i], WM_SETFONT, (WPARAM)newUI, TRUE);
        }
    }

    for (int i = 0; i < VISIBLE_TABS; i++) {
        if (hFileTabs[i]) {
            SendMessageW(hFileTabs[i], WM_SETFONT, (WPARAM)newUI, TRUE);
        }

        if (hTabClose[i]) {
            SendMessageW(hTabClose[i], WM_SETFONT, (WPARAM)newUI, TRUE);
        }
    }

    if (hEditor) {
        SendMessageW(hEditor, WM_SETFONT, (WPARAM)newCode, TRUE);
    }

    if (hResult) {
        SendMessageW(hResult, WM_SETFONT, (WPARAM)newCode, TRUE);
    }

    if (hUIFont)
        DeleteObject(hUIFont);

    if (hCodeFont)
        DeleteObject(hCodeFont);

    hUIFont = newUI;
    hCodeFont = newCode;
}

/* =========================================================
   THEME
   ========================================================= */

static void ApplyTheme(void) {
    if (themeMode == 1) {
        bgColor = RGB(35, 39, 47);
        editColor = RGB(25, 28, 34);
        textColor = RGB(235, 235, 235);
    }
    else if (themeMode == 2) {
        bgColor = RGB(230, 240, 255);
        editColor = RGB(250, 252, 255);
        textColor = RGB(20, 40, 80);
    }
    else {
        bgColor = RGB(245, 248, 252);
        editColor = RGB(255, 255, 255);
        textColor = RGB(20, 20, 20);
    }

    HBRUSH newBackground = CreateSolidBrush(bgColor);

    HBRUSH newEditBackground = CreateSolidBrush(editColor);

    HBRUSH oldBackground = hBackground;
    HBRUSH oldEditBackground = hEditBackground;

    hBackground = newBackground;
    hEditBackground = newEditBackground;

    if (hMain) {
        RedrawWindow(hMain, NULL, NULL, RDW_INVALIDATE | RDW_ERASE | RDW_ALLCHILDREN);
    }

    if (oldBackground)
        DeleteObject(oldBackground);

    if (oldEditBackground)
        DeleteObject(oldEditBackground);
}

/* =========================================================
   RESULT
   ========================================================= */

static void ShowResultTab(int tab) {
    currentTab = tab;

    SetWindowTextW(hResult, tab == 0 ? resultText : errorText);
}

/* =========================================================
   GET CODE
   ========================================================= */

static char* GetEditorCode(void) {
    wchar_t* wide = ReadEditor();

    if (!wide)
        return NULL;

    char* code = WideToUtf8Alloc(wide);

    free(wide);

    return code;
}

/* =========================================================
   RUN - DUMMY PROCESSING
   ========================================================= */

static void RunCode(void) {
    wchar_t* code = ReadEditor();

    if (!code) {
        MessageBoxW(hMain, L"?R?[?h?????g??????????????????B",
            L"?G????[", MB_OK | MB_ICONERROR);
        return;
    }

    resultText[0] = L'\0';
    errorText[0] = L'\0';

    if (wcslen(code) == 0) {
        wcscpy_s(errorText, 8192,
            L"?G????[?F?R?[?h???g????????????????B");

        ShowResultTab(1);
    }
    else {
        wcscpy_s(resultText, 8192,
            L"?_?~?[???s???????????????B\r\n\r\n"
            L"?R?[?h???g??????m?hF?????????B\r\n"
            L"?I???R?[?h: 0");

        ShowResultTab(0);
    }

    free(code);
}
/* =========================================================
   SAVE
   ========================================================= */

static BOOL SaveCode(void) {
    if (fileCount <= 0)
        return FALSE;

    wchar_t filename[MAX_PATH];

    CodeFile* f = &files[activeFile];

    if (f->path[0]) {
        wcscpy_s(filename, MAX_PATH, f->path);
    }
    else {
        wcscpy_s(filename, MAX_PATH, f->name);

        OPENFILENAMEW ofn = { 0 };

        ofn.lStructSize = sizeof(ofn);
        ofn.hwndOwner = hMain;
        ofn.lpstrFile = filename;
        ofn.nMaxFile = MAX_PATH;

        ofn.lpstrFilter = L"C Files (.c)\0.c\0"
            L"All Files (.)\0*.*\0";

        ofn.lpstrDefExt = L"c";

        ofn.Flags = OFN_OVERWRITEPROMPT | OFN_PATHMUSTEXIST;

        if (!GetSaveFileNameW(&ofn))
            return FALSE;
    }

    char* code = GetEditorCode();

    if (!code)
        return FALSE;

    FILE* fp = NULL;

    BOOL ok = FALSE;

    if (_wfopen_s(&fp, filename, L"wb") == 0 && fp) {
        size_t length = strlen(code);

        size_t written = fwrite(code, 1, length, fp);

        int closed = fclose(fp);

        ok = (written == length && closed == 0);
    }

    free(code);

    if (ok) {
        wcscpy_s(f->path, MAX_PATH, filename);

        const wchar_t* slash = wcsrchr(filename, L'\\');

        const wchar_t* slash2 = wcsrchr(filename, L'/');

        if (slash2 && (!slash || slash2 > slash)) {
            slash = slash2;
        }

        wcscpy_s(f->name, MAX_PATH, slash ? slash + 1 : filename);

        f->dirty = FALSE;

        RememberEditor();

        UpdateTabButtons();

        MessageBoxW(hMain, L"\u30d5\u30a1\u30a4\u30eb\u3092\u4fdd\u5b58\u3057\u307e\u3057\u305f\u3002",
            L"\u4fdd\u5b58\u5b8c\u4e86", MB_OK | MB_ICONINFORMATION);
    }
    else {
        MessageBoxW(hMain, L"\u4fdd\u5b58\u306b\u5931\u6557\u3057\u307e\u3057\u305f\u3002",
            L"\u30a8\u30e9\u30fc", MB_OK | MB_ICONERROR);
    }

    return ok;
}

/* =========================================================
   COPY - ORIGINAL FUNCTION (UNCHANGED)
   ========================================================= */

static void CopyCode(void) {
    wchar_t* code = ReadEditor();

    if (!code)
        return;

    size_t bytes = (wcslen(code) + 1) * sizeof(wchar_t);

    HGLOBAL memory = GlobalAlloc(GMEM_MOVEABLE, bytes);

    if (!memory) {
        free(code);
        return;
    }

    void* destination = GlobalLock(memory);

    if (!destination) {
        GlobalFree(memory);
        free(code);
        return;
    }

    memcpy(destination, code, bytes);

    GlobalUnlock(memory);

    if (OpenClipboard(hMain)) {
        EmptyClipboard();

        if (SetClipboardData(CF_UNICODETEXT, memory)) {
            memory = NULL;
        }

        CloseClipboard();
    }

    if (memory) {
        GlobalFree(memory);

        MessageBoxW(hMain, L"\u30b3\u30d4\u30fc\u3067\u304d\u307e\u305b\u3093\u3067\u3057\u305f\u3002",
            L"\u30a8\u30e9\u30fc", MB_OK | MB_ICONERROR);
    }

    free(code);
}

/* =========================================================
   GIT
   ========================================================= */

static void OpenGitRepository(void) {
    HINSTANCE result = ShellExecuteW(hMain, L"open", L"explorer.exe", L".", NULL, SW_SHOWNORMAL);

    if ((INT_PTR)result <= 32) {
        MessageBoxW(hMain, L"\u30d5\u30a9\u30eb\u30c0\u30fc\u3092\u958b\u3051\u307e\u305b\u3093\u3002",
            L"\u30a8\u30e9\u30fc", MB_OK | MB_ICONERROR);
    }
}

/* =========================================================
   VALIDATE FILE NAME
   ========================================================= */

static BOOL ValidFileName(const wchar_t* name) {
    if (!name || !*name || wcslen(name) >= MAX_PATH) {
        return FALSE;
    }

    const wchar_t* invalid = L"\\/:*?\"<>|";

    if (wcspbrk(name, invalid))
        return FALSE;

    size_t length = wcslen(name);

    if (name[length - 1] == L' ' || name[length - 1] == L'.') {
        return FALSE;
    }

    if (length < 3 || _wcsicmp(name + length - 2, L".c") != 0) {
        return FALSE;
    }

    return TRUE;
}

/* =========================================================
   CONFIRM RENAME
   ========================================================= */

static void ConfirmRename(void) {
    wchar_t name[MAX_PATH];

    GetWindowTextW(hRenameEdit, name, MAX_PATH);

    if (!ValidFileName(name)) {
        MessageBoxW(hRenameWindow,
            L"\u6709\u52b9\u306a .c "
            L"\u30d5\u30a1\u30a4\u30eb\u540d\u3092\u5165\u529b\u3057\u3066\u304f\u3060\u3055"
            L"\u3044\u3002",
            L"\u30a8\u30e9\u30fc", MB_OK | MB_ICONWARNING);

        return;
    }

    for (int i = 0; i < fileCount; i++) {
        if (i != activeFile && _wcsicmp(name, files[i].name) == 0) {
            MessageBoxW(hRenameWindow,
                L"\u540c\u3058\u540d\u524d\u306e\u30bf\u30d6\u304c\u3042\u308a\u307e\u3059\u3002",
                L"\u30a8\u30e9\u30fc", MB_OK | MB_ICONWARNING);

            return;
        }
    }

    CodeFile* f = &files[activeFile];

    if (f->path[0] && _wcsicmp(name, f->name) != 0) {
        wchar_t newPath[MAX_PATH];

        wcscpy_s(newPath, MAX_PATH, f->path);

        wchar_t* slash = wcsrchr(newPath, L'\\');

        if (!slash)
            slash = wcsrchr(newPath, L'/');

        if (!slash)
            return;

        *(slash + 1) = L'\0';

        if (wcslen(newPath) + wcslen(name) >= MAX_PATH) {
            return;
        }

        wcscat_s(newPath, MAX_PATH, name);

        if (!MoveFileW(f->path, newPath)) {
            MessageBoxW(
                hRenameWindow,
                L"\u30d5\u30a1\u30a4\u30eb\u540d\u3092\u5909\u66f4\u3067\u304d\u307e\u305b\u3093\u3002",
                L"\u30a8\u30e9\u30fc", MB_OK | MB_ICONERROR);

            return;
        }

        wcscpy_s(f->path, MAX_PATH, newPath);
    }

    wcscpy_s(f->name, MAX_PATH, name);

    UpdateTabButtons();

    DestroyWindow(hRenameWindow);
}

/* =========================================================
   RENAME WINDOW PROCEDURE
   ========================================================= */

static LRESULT CALLBACK RenameProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    switch (msg) {
    case WM_CREATE: {
        hRenameWindow = hwnd;

        CreateWindowW(L"STATIC", L"\u65b0\u3057\u3044\u30d5\u30a1\u30a4\u30eb\u540d\uff1a",
            WS_CHILD | WS_VISIBLE, 16, 15, 250, 24, hwnd, NULL, GetModuleHandleW(NULL), NULL);

        hRenameEdit =
            CreateWindowExW(WS_EX_CLIENTEDGE, L"EDIT", files[activeFile].name,
                WS_CHILD | WS_VISIBLE | WS_TABSTOP | ES_AUTOHSCROLL, 16, 43, 295, 28, hwnd,
                (HMENU)(INT_PTR)ID_RENAME_EDIT, GetModuleHandleW(NULL), NULL);

        CreateWindowW(L"BUTTON", L"OK", WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_DEFPUSHBUTTON, 118, 85,
            90, 30, hwnd, (HMENU)(INT_PTR)ID_RENAME_OK, GetModuleHandleW(NULL), NULL);

        CreateWindowW(L"BUTTON", L"\u30ad\u30e3\u30f3\u30bb\u30eb", WS_CHILD | WS_VISIBLE | WS_TABSTOP,
            218, 85, 94, 30, hwnd, (HMENU)(INT_PTR)ID_RENAME_CANCEL, GetModuleHandleW(NULL),
            NULL);

        SendMessageW(hRenameEdit, WM_SETFONT, (WPARAM)hUIFont, TRUE);

        SetFocus(hRenameEdit);

        SendMessageW(hRenameEdit, EM_SETSEL, 0, -1);

        return 0;
    }

    case WM_COMMAND: {
        int id = LOWORD(wParam);

        if (id == ID_RENAME_OK) {
            ConfirmRename();
            return 0;
        }

        if (id == ID_RENAME_CANCEL) {
            DestroyWindow(hwnd);
            return 0;
        }

        break;
    }

    case WM_CLOSE:
        DestroyWindow(hwnd);
        return 0;

    case WM_DESTROY:
        hRenameWindow = NULL;

        EnableWindow(hMain, TRUE);
        SetForegroundWindow(hMain);

        return 0;
    }

    return DefWindowProcW(hwnd, msg, wParam, lParam);
}

/* =========================================================
   OPEN RENAME WINDOW
   ========================================================= */

static void OpenRenameWindow(void) {
    if (hRenameWindow) {
        SetForegroundWindow(hRenameWindow);
        return;
    }

    RECT rc;

    GetWindowRect(hMain, &rc);

    int x = rc.left + (rc.right - rc.left - 340) / 2;

    int y = rc.top + (rc.bottom - rc.top - 170) / 2;

    HWND hwnd = CreateWindowExW(WS_EX_DLGMODALFRAME, L"TaskDepotRename",
        L"\u30d5\u30a1\u30a4\u30eb\u540d\u306e\u5909\u66f4",
        WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU, x, y, 340, 170, hMain, NULL,
        GetModuleHandleW(NULL), NULL);

    if (hwnd) {
        EnableWindow(hMain, FALSE);

        ShowWindow(hwnd, SW_SHOW);
        SetForegroundWindow(hwnd);
        SetFocus(hRenameEdit);
    }
}

/* =========================================================
   CONFIRM EXIT
   ========================================================= */

static BOOL ConfirmExit(void) {
    RememberEditor();

    for (int i = 0; i < fileCount; i++) {
        if (files[i].dirty) {
            int answer =
                MessageBoxW(hMain,
                    L"\u672a\u4fdd\u5b58\u306e\u5909\u66f4\u304c\u3042\u308a\u307e\u3059\u3002"
                    L"\u4fdd\u5b58\u305b\u305a\u306b\u7d42\u4e86\u3057\u307e\u3059\u304b\uff1f",
                    L"\u78ba\u8a8d", MB_YESNO | MB_ICONWARNING);

            return answer == IDYES;
        }
    }

    return TRUE;
}

/* =========================================================
   WINDOW PROCEDURE
   ========================================================= */

LRESULT CALLBACK WindowProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    switch (msg) {
    case WM_CREATE: {
        hMain = hwnd;
        hMenuTitle = AddControl(
            L"STATIC",
            L"C\u8a00\u8a9e\u30a8\u30e9\u30fc\u89e3\u8aac\u30c4\u30fc\u30eb",
            SS_CENTER, 0);

        hStart = AddControl(
            L"BUTTON",
            L"\u958b\u59cb",
            BS_PUSHBUTTON, ID_START);

        hExplain = AddControl(
            L"BUTTON",
            L"\u8aac\u660e",
            BS_PUSHBUTTON, ID_EXPLAIN);

        hBack = AddControl(
            L"BUTTON",
            L"\u623b\u308b",
            BS_PUSHBUTTON, ID_BACK);

        hExplainText = AddControl(
            L"EDIT",
            L"\u64cd\u4f5c\u65b9\u6cd5\u306e\u8aac\u660e\r\n\r\n"

            L"1. +\r\n"
            L"\u65b0\u3057\u3044C\u8a00\u8a9e\u306e"
            L"\u30d5\u30a1\u30a4\u30eb\u3092\u4f5c\u6210\u3059\u308b\u3002\r\n\r\n"

            L"2. \u00d7\r\n"
            L"\u30d5\u30a1\u30a4\u30eb\u306e\u30bf\u30d6\u3092"
            L"\u9589\u3058\u308b\u3002\r\n\r\n"

            L"3. \u30b3\u30d4\u30fc\r\n"
            L"\u5165\u529b\u3057\u305f\u30b3\u30fc\u30c9\u3092"
            L"\u30b3\u30d4\u30fc\u3059\u308b\u3002\r\n\r\n"

            L"4. \u4fdd\u5b58\r\n"
            L"\u30b3\u30fc\u30c9\u3092\u4fdd\u5b58\u3059\u308b\u3002\r\n\r\n"

            L"5. \u5b9f\u884c\r\n"
            L"\u30b3\u30fc\u30c9\u306e\u5b9f\u884c\u7d50\u679c\u3092"
            L"\u78ba\u8a8d\u3059\u308b\u3002"
            L"\uff08\u73fe\u5728\u306f\u6a21\u64ec\u51e6\u7406\uff09\r\n\r\n"

            L"6. \u7d50\u679c\r\n"
            L"\u5b9f\u884c\u7d50\u679c\u3092\u8868\u793a\u3059\u308b\u3002\r\n\r\n"

            L"7. \u30a8\u30e9\u30fc\r\n"
            L"\u30a8\u30e9\u30fc\u60c5\u5831\u3092"
            L"\u8868\u793a\u3059\u308b\u3002\r\n\r\n"

            L"8. \u30d5\u30a9\u30f3\u30c8\u30b5\u30a4\u30ba\r\n"
            L"\u6587\u5b57\u306e\u5927\u304d\u3055\u3092"
            L"\u5909\u66f4\u3059\u308b\u3002\r\n\r\n"

            L"9. \u30c6\u30fc\u30de\u5909\u66f4\r\n"
            L"\u753b\u9762\u306e\u8272\u3092"
            L"\u5909\u66f4\u3059\u308b\u3002\r\n\r\n"

            L"10. \u623b\u308b\r\n"
            L"\u30e1\u30cb\u30e5\u30fc\u753b\u9762\u306b"
            L"\u623b\u308b\u3002",

            WS_BORDER | WS_VSCROLL |
            ES_MULTILINE | ES_READONLY |
            ES_AUTOVSCROLL | ES_LEFT, 604);
               

        hLabelFont = AddControl(L"STATIC", L"\u30d5\u30a9\u30f3\u30c8\u30b5\u30a4\u30ba\uff1a", 0, 0);

        hFont = AddControl(L"COMBOBOX", L"", CBS_DROPDOWNLIST | WS_VSCROLL, ID_FONT);

        const wchar_t* sizes[] = { L"12", L"14", L"16", L"18", L"20" };

        for (int i = 0; i < 5; i++) {
            SendMessageW(hFont, CB_ADDSTRING, 0, (LPARAM)sizes[i]);
        }

        SendMessageW(hFont, CB_SETCURSEL, 1, 0);

        hLabelTheme = AddControl(L"STATIC", L"\u30c6\u30fc\u30de\u5909\u66f4\uff1a", 0, 0);

        hTheme = AddControl(L"COMBOBOX", L"", CBS_DROPDOWNLIST | WS_VSCROLL, ID_THEME);

        SendMessageW(hTheme, CB_ADDSTRING, 0, (LPARAM)L"\u30e9\u30a4\u30c8");

        SendMessageW(hTheme, CB_ADDSTRING, 0, (LPARAM)L"\u30c0\u30fc\u30af");

        SendMessageW(hTheme, CB_ADDSTRING, 0, (LPARAM)L"\u30ab\u30b9\u30bf\u30e0");

        SendMessageW(hTheme, CB_SETCURSEL, 0, 0);

        hLabelCode = AddControl(L"STATIC", L"\u30b3\u30fc\u30c9\u5165\u529b", 0, 0);

        hLabelResult = AddControl(L"STATIC", L"\u5b9f\u884c\u7d50\u679c", 0, 0);

        /*
           FILE TABS AND CLOSE BUTTONS
        */

        for (int i = 0; i < VISIBLE_TABS; i++) {
            hFileTabs[i] = AddControl(L"BUTTON", L"", BS_PUSHBUTTON | BS_NOTIFY, ID_FILE_BASE + i);

            hTabClose[i] = AddControl(L"BUTTON", L"\u00D7", BS_PUSHBUTTON, ID_TAB_CLOSE_BASE + i);
        }

        hTabAdd = AddControl(L"BUTTON", L"+", BS_PUSHBUTTON, ID_TAB_ADD);

        /*
           COPY - ORIGINAL CONTROL
        */

        hCopy = AddControl(L"BUTTON", L"\u30b3\u30d4\u30fc", BS_PUSHBUTTON, ID_COPY);

        hTabResult = AddControl(L"BUTTON", L"\u7d50\u679c", BS_PUSHBUTTON, ID_TAB_RESULT);

        hTabError = AddControl(L"BUTTON", L"\u30a8\u30e9\u30fc", BS_PUSHBUTTON, ID_TAB_ERROR);

        hEditor = AddControl(L"EDIT", L"",
            WS_BORDER | WS_VSCROLL | WS_HSCROLL | ES_MULTILINE | ES_AUTOVSCROLL |
            ES_AUTOHSCROLL | ES_WANTRETURN,
            ID_EDITOR);

        SendMessageW(hEditor, EM_SETLIMITTEXT, MAX_CODE, 0);

        hResult =
            AddControl(L"EDIT", L"",
                WS_BORDER | WS_VSCROLL | ES_MULTILINE | ES_AUTOVSCROLL | ES_READONLY, ID_RESULT);

        hRun = AddControl(L"BUTTON", L"\u5b9f\u884c", BS_PUSHBUTTON, ID_RUN);

        hSave = AddControl(L"BUTTON", L"\u4fdd\u5b58", BS_PUSHBUTTON, ID_SAVE);

        hGit = AddControl(L"BUTTON", L"Git \u30ea\u30dd\u30b8\u30c8\u30ea", BS_PUSHBUTTON, ID_GIT);

        wcscpy_s(files[0].name, MAX_PATH, L"main.c");

        files[0].code = (wchar_t*)calloc(1, sizeof(wchar_t));

        if (!files[0].code)
            return -1;

        fileCount = 1;
        activeFile = 0;

        UpdateFonts();
        ApplyTheme();
        UpdateLayout();
        UpdateTabButtons();
        ShowPage(0);

        return 0;
    }

    case WM_SIZE:
        UpdateLayout();
        return 0;

    case WM_COMMAND: {
        int id = LOWORD(wParam);
        int notification = HIWORD(wParam);
        if (id == ID_START && notification == BN_CLICKED) {
            ShowPage(1);
            return 0;
        }

        if (id == ID_EXPLAIN && notification == BN_CLICKED) {
            ShowPage(2);
            return 0;
        }

        if (id == ID_BACK && notification == BN_CLICKED) {
            ShowPage(0);
            return 0;
        }

        /*
           CLOSE TAB
        */

        if (id >= ID_TAB_CLOSE_BASE && id < ID_TAB_CLOSE_BASE + VISIBLE_TABS) {
            int index = firstVisible + id - ID_TAB_CLOSE_BASE;

            if (notification == BN_CLICKED) {
                CloseFileTab(index);
            }

            return 0;
        }

        /*
           FILE TAB
        */

        if (id >= ID_FILE_BASE && id < ID_FILE_BASE + VISIBLE_TABS) {
            int index = firstVisible + id - ID_FILE_BASE;

            if (index < fileCount) {
                if (notification == BN_CLICKED) {
                    SwitchFile(index);
                }
                else if (notification == BN_DOUBLECLICKED) {
                    SwitchFile(index);
                    OpenRenameWindow();
                }
            }

            return 0;
        }

        /*
           EDITOR CHANGED
        */

        if (id == ID_EDITOR && notification == EN_CHANGE && !loadingEditor && fileCount > 0) {
            files[activeFile].dirty = TRUE;

            UpdateTabButtons();

            return 0;
        }

        /*
           RUN
        */

        if (id == ID_RUN && notification == BN_CLICKED) {

            int length = GetWindowTextLengthW(hEditor);

            if (length == 0) {
                wcscpy_s(resultText, 8192,
                    L"?R?[?h???g????????????????B");
            }
            else {
                wcscpy_s(resultText, 8192,
                    L"?R?[?h?????????????????B\r\n"
                    L"?R??g?p?C???E???s?@?h\???????e??????B");
            }

            ShowResultTab(0);
            return 0;
        }

        /*
           SAVE
        */

        if (id == ID_SAVE && notification == BN_CLICKED) {
            SaveCode();
            return 0;
        }

        /*
           GIT
        */

        if (id == ID_GIT && notification == BN_CLICKED) {
            OpenGitRepository();
            return 0;
        }

        /*
           COPY - ORIGINAL BEHAVIOR
        */

        if (id == ID_COPY && notification == BN_CLICKED) {
            CopyCode();
            return 0;
        }

        /*
           ADD FILE
        */

        if (id == ID_TAB_ADD && notification == BN_CLICKED) {
            AddNewFile();
            return 0;
        }

        /*
           RESULT TAB
        */

        if (id == ID_TAB_RESULT && notification == BN_CLICKED) {
            ShowResultTab(0);
            return 0;
        }

        /*
           ERROR TAB
        */

        if (id == ID_TAB_ERROR && notification == BN_CLICKED) {
            ShowResultTab(1);
            return 0;
        }

        /*
           FONT SIZE
        */

        if (id == ID_FONT && notification == CBN_SELCHANGE) {
            int index = (int)SendMessageW(hFont, CB_GETCURSEL, 0, 0);

            int sizes[] = { 12, 14, 16, 18, 20 };

            if (index >= 0 && index < 5) {
                fontSize = sizes[index];

                UpdateFonts();
            }

            return 0;
        }

        /*
           THEME
        */

        if (id == ID_THEME && notification == CBN_SELCHANGE) {
            themeMode = (int)SendMessageW(hTheme, CB_GETCURSEL, 0, 0);

            ApplyTheme();

            return 0;
        }

        return 0;
    }

    case WM_CTLCOLOREDIT:
    case WM_CTLCOLORSTATIC: {
        HDC hdc = (HDC)wParam;
        HWND control = (HWND)lParam;

        SetTextColor(hdc, textColor);

        if (control == hEditor || control == hResult) {
            SetBkColor(hdc, editColor);

            return (LRESULT)hEditBackground;
        }

        SetBkColor(hdc, bgColor);

        return (LRESULT)hBackground;
    }

    case WM_ERASEBKGND: {
        if (!hBackground)
            break;

        RECT rect;

        GetClientRect(hwnd, &rect);

        FillRect((HDC)wParam, &rect, hBackground);

        return 1;
    }

    case WM_GETMINMAXINFO: {
        MINMAXINFO* info = (MINMAXINFO*)lParam;

        info->ptMinTrackSize.x = 740;
        info->ptMinTrackSize.y = 390;

        return 0;
    }

    case WM_CLOSE: {
        if (ConfirmExit())
            DestroyWindow(hwnd);

        return 0;
    }

    case WM_DESTROY: {
        for (int i = 0; i < fileCount; i++) {
            free(files[i].code);
        }

        PostQuitMessage(0);

        return 0;
    }
    }

    return DefWindowProcW(hwnd, msg, wParam, lParam);
}

/* =========================================================
   MAIN
   ========================================================= */

int WINAPI WinMain(HINSTANCE hInstance, HINSTANCE hPrevInstance, LPSTR lpCmdLine, int nCmdShow) {
    (void)hPrevInstance;
    (void)lpCmdLine;

    SetProcessDPIAware();

    WNDCLASSW wc = { 0 };

    wc.lpfnWndProc = WindowProc;
    wc.hInstance = hInstance;
    wc.lpszClassName = L"TaskDepotWindow";

    wc.hbrBackground = (HBRUSH)(COLOR_WINDOW + 1);

    wc.hCursor = LoadCursorW(NULL, IDC_ARROW);

    if (!RegisterClassW(&wc))
        return 1;

    WNDCLASSW renameClass = { 0 };

    renameClass.lpfnWndProc = RenameProc;
    renameClass.hInstance = hInstance;

    renameClass.lpszClassName = L"TaskDepotRename";

    renameClass.hbrBackground = (HBRUSH)(COLOR_BTNFACE + 1);

    renameClass.hCursor = LoadCursorW(NULL, IDC_ARROW);

    if (!RegisterClassW(&renameClass))
        return 1;

    RECT workArea;

    SystemParametersInfoW(SPI_GETWORKAREA, 0, &workArea, 0);

    int availableW = workArea.right - workArea.left;

    int availableH = workArea.bottom - workArea.top;

    int windowW = availableW - 80;
    int windowH = availableH - 80;

    if (windowW > 1100)
        windowW = 1100;

    if (windowH > 750)
        windowH = 750;

    if (windowW < 740)
        windowW = availableW;

    if (windowH < 390)
        windowH = availableH;

    int x = workArea.left + (availableW - windowW) / 2;

    int y = workArea.top + (availableH - windowH) / 2;

    HWND hwnd = CreateWindowExW(0, L"TaskDepotWindow", L"our-taskdepot", WS_OVERLAPPEDWINDOW, x, y,
        windowW, windowH, NULL, NULL, hInstance, NULL);

    if (!hwnd)
        return 1;

    ShowWindow(hwnd, nCmdShow);

    UpdateWindow(hwnd);

    MSG msg;

    while (GetMessageW(&msg, NULL, 0, 0) > 0) {
        if (hRenameWindow && IsDialogMessageW(hRenameWindow, &msg)) {
            continue;
        }

        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }

    if (hUIFont)
        DeleteObject(hUIFont);

    if (hCodeFont)
        DeleteObject(hCodeFont);

    if (hBackground)
        DeleteObject(hBackground);

    if (hEditBackground)
        DeleteObject(hEditBackground);

    return (int)msg.wParam;
}