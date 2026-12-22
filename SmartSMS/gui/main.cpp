// Smart SMS - Win32 GUI. Reads STUDENTS.DAT; every write is done by SMS.COM.
#include <windows.h>
#include <commctrl.h>
#include <algorithm>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <filesystem>
#include <fstream>
#include <regex>
#include <string>
#include <vector>
#pragma comment(lib, "comctl32.lib")
namespace fs = std::filesystem;
using std::string;

const int N = 12;
const int SIZE_[N] = {1,6,25,25,2,1,4,1,15,30,40,8};
const char* LABEL[N] = {"Status (A/I)","Student ID (6 digits)","Full name","Father's name",
    "Age (15-80)","Gender (M/F)","Department","Semester (1-8)","Phone","Email","Address","Registered"};
const char* RULE[N-1] = {"[AI]","[0-9]{6}","[A-Za-z][A-Za-z .'-]*","[A-Za-z][A-Za-z .'-]*",
    "1[5-9]|[2-7][0-9]|80","[MF]","CS|SE|IT|EE|BBA","[1-8]","\\+?[0-9]{7,14}",
    "[^@ ]+@[^@ ]+\\.[^@ ]+",".+"};
const char* DEPTS[5] = {"CS","SE","IT","EE","BBA"};
struct Student { string f[N]; };
enum { ID_SEARCH = 100, ID_DEPT, ID_SORT, ID_ADD, ID_EDIT, ID_VIEW, ID_DEL, ID_SAMPLE };

HWND mainWin, search, deptBox, sortBox, list, stats, form, boxes[N-1];
fs::path asmDir;
std::vector<Student> shown;
Student editing;
bool isEdit = false;

HWND make(const char* cls, const char* text, DWORD style, int x, int y, int w, int h, HWND parent, int id = 0) {
    HWND c = CreateWindowExA(0, cls, text, WS_CHILD | WS_VISIBLE | style, x, y, w, h, parent,
                             (HMENU)(INT_PTR)id, GetModuleHandleA(nullptr), nullptr);
    SendMessageA(c, WM_SETFONT, (WPARAM)GetStockObject(DEFAULT_GUI_FONT), TRUE);
    return c;
}
string text(HWND h) {
    char buf[256] = {};
    GetWindowTextA(h, buf, sizeof buf);
    string s = buf;
    size_t a = s.find_first_not_of(' '), b = s.find_last_not_of(' ');
    return a == string::npos ? "" : s.substr(a, b - a + 1);
}
string lower(string s) { for (char& c : s) c = (char)tolower((unsigned char)c); return s; }
void say(const string& m, HWND owner = nullptr) {
    MessageBoxA(owner ? owner : mainWin, m.c_str(), "Smart SMS", MB_OK | MB_ICONINFORMATION);
}

// Walk up from the .exe until the asm folder is found
fs::path findAsm() {
    char exe[MAX_PATH];
    GetModuleFileNameA(nullptr, exe, MAX_PATH);
    for (fs::path p = fs::path(exe).parent_path(); p != p.root_path(); p = p.parent_path())
        if (fs::exists(p / "asm" / "SMS.ASM")) return p / "asm";
    return fs::current_path() / "asm";
}

std::vector<Student> load() {
    std::ifstream in(asmDir / "STUDENTS.DAT", std::ios::binary);
    std::vector<Student> rows;
    char rec[160];
    while (in.read(rec, 160)) {
        Student s; int pos = 0;
        for (int i = 0; i < N; pos += SIZE_[i++]) {
            string v(rec + pos, SIZE_[i]);
            s.f[i] = v.substr(0, v.find_last_not_of(' ') + 1);
        }
        rows.push_back(s);
    }
    return rows;
}

// Write REQ.DAT, run SMS.COM in DOSBox, return the status character
bool execute(char cmd, const Student& s, HWND owner = nullptr) {
    if (!fs::exists(asmDir / "SMS.COM")) { say("Compile SMS.ASM and put SMS.COM in the asm folder.", owner); return false; }
    fs::path req = asmDir / "REQ.DAT", res = asmDir / "RES.DAT";
    std::error_code ec;
    fs::remove(res, ec);
    {
        std::ofstream out(req, std::ios::binary);
        out << cmd;
        for (int i = 0; i < N; i++) { string v = s.f[i]; v.resize(SIZE_[i], ' '); out << v; }
        out << "\r\n";
    }
    const char* env = std::getenv("DOSBOX");
    string dosbox = env ? env : "C:\\Program Files (x86)\\DOSBox-0.74-3\\DOSBox.exe";
    string line = "\"" + dosbox + "\" -noconsole -c \"mount c \\\"" + asmDir.string() +
                  "\\\"\" -c \"c:\" -c \"SMS.COM\" -c \"exit\"";
    SetEnvironmentVariableA("SDL_VIDEODRIVER", "dummy");
    STARTUPINFOA si = { sizeof si };
    PROCESS_INFORMATION pi = {};
    if (!CreateProcessA(nullptr, &line[0], nullptr, nullptr, FALSE, 0, nullptr, nullptr, &si, &pi)) {
        fs::remove(req, ec);
        say("Could not start DOSBox. Set the DOSBOX variable to DOSBox.exe.", owner);
        return false;
    }
    if (WaitForSingleObject(pi.hProcess, 30000) == WAIT_TIMEOUT) TerminateProcess(pi.hProcess, 1);
    CloseHandle(pi.hThread); CloseHandle(pi.hProcess);
    fs::remove(req, ec);
    char code = '4';
    std::ifstream(res, std::ios::binary).get(code);
    if (code == '0') return true;
    say(code == '1' ? "That student ID already exists." : code == '2' ? "Student not found." :
        code == '3' ? "The assembly program rejected the input." : "File error.", owner);
    return false;
}

void refresh() {
    std::vector<Student> all = load();
    string q = lower(text(search)), d = text(deptBox);
    shown.clear();
    int active = 0, count[5] = {};
    for (const Student& s : all) {
        if (s.f[0] == "A") active++;
        for (int i = 0; i < 5; i++) if (s.f[6] == DEPTS[i]) count[i]++;
        if ((s.f[1].find(q) != string::npos || lower(s.f[2]).find(q) != string::npos) && (d == "All" || s.f[6] == d))
            shown.push_back(s);
    }
    if (SendMessageA(sortBox, BM_GETCHECK, 0, 0) == BST_CHECKED)
        std::sort(shown.begin(), shown.end(), [](const Student& a, const Student& b) { return a.f[1] < b.f[1]; });
    ListView_DeleteAllItems(list);
    const int col[6] = {1,2,6,7,8,0};
    for (int r = 0; r < (int)shown.size(); r++)
        for (int c = 0; c < 6; c++) {
            string v = c == 5 ? (shown[r].f[0] == "A" ? "Active" : "Inactive") : shown[r].f[col[c]];
            LVITEMA it = {};
            it.mask = LVIF_TEXT; it.iItem = r; it.iSubItem = c; it.pszText = &v[0];
            SendMessageA(list, c ? LVM_SETITEMA : LVM_INSERTITEMA, 0, (LPARAM)&it);
        }
    string info = "Total: " + std::to_string(all.size()) + "   Active: " + std::to_string(active) +
                  "   Inactive: " + std::to_string(all.size() - active) + "     |";
    for (int i = 0; i < 5; i++) info += "   " + string(DEPTS[i]) + ": " + std::to_string(count[i]);
    SetWindowTextA(stats, info.c_str());
}

string today() {
    char d[9]; time_t t = time(nullptr);
    strftime(d, sizeof d, "%Y%m%d", localtime(&t));
    return d;
}

void save() {
    Student s;
    for (int i = 0; i < N - 1; i++) {
        s.f[i] = text(boxes[i]);
        bool ascii = std::all_of(s.f[i].begin(), s.f[i].end(), [](unsigned char c) { return c >= 32 && c < 127; });
        if ((int)s.f[i].size() > SIZE_[i] || !ascii || !std::regex_match(s.f[i], std::regex(RULE[i]))) {
            say("Check " + string(LABEL[i]) + " (maximum " + std::to_string(SIZE_[i]) + " characters).", form);
            return;
        }
    }
    s.f[11] = isEdit ? editing.f[11] : today();
    if (execute(isEdit ? 'U' : 'A', s, form)) { say("Student saved.", form); DestroyWindow(form); refresh(); }
}

LRESULT CALLBACK formProc(HWND h, UINT m, WPARAM w, LPARAM l) {
    if (m == WM_COMMAND && LOWORD(w) == IDOK) { save(); return 0; }
    if (m == WM_COMMAND && LOWORD(w) == IDCANCEL) { DestroyWindow(h); return 0; }
    if (m == WM_CLOSE) { DestroyWindow(h); return 0; }
    if (m == WM_DESTROY) { EnableWindow(mainWin, TRUE); SetForegroundWindow(mainWin); form = nullptr; }
    return DefWindowProcA(h, m, w, l);
}

void openForm(bool edit) {
    isEdit = edit;
    form = CreateWindowExA(WS_EX_DLGMODALFRAME, "SmsForm", edit ? "Edit student" : "Add student",
        WS_POPUP | WS_CAPTION | WS_SYSMENU | WS_VISIBLE, 250, 100, 440, 440, mainWin, nullptr, GetModuleHandleA(nullptr), nullptr);
    const std::vector<std::vector<string>> choice = {{"A","I"}, {"M","F"},
        {"CS","SE","IT","EE","BBA"}, {"1","2","3","4","5","6","7","8"}};
    for (int i = 0; i < N - 1; i++) {
        int k = i == 0 ? 0 : i == 5 ? 1 : i == 6 ? 2 : i == 7 ? 3 : -1;
        make("STATIC", LABEL[i], 0, 15, 18 + i * 31, 140, 20, form);
        if (k >= 0) {
            boxes[i] = make("COMBOBOX", "", CBS_DROPDOWNLIST | WS_TABSTOP, 160, 15 + i * 31, 245, 220, form);
            for (const string& v : choice[k]) SendMessageA(boxes[i], CB_ADDSTRING, 0, (LPARAM)v.c_str());
            SendMessageA(boxes[i], CB_SETCURSEL, 0, 0);
            if (edit) SendMessageA(boxes[i], CB_SELECTSTRING, (WPARAM)-1, (LPARAM)editing.f[i].c_str());
        } else {
            boxes[i] = make("EDIT", edit ? editing.f[i].c_str() : "", WS_BORDER | WS_TABSTOP | ES_AUTOHSCROLL,
                            160, 15 + i * 31, 245, 23, form);
            SendMessageA(boxes[i], EM_LIMITTEXT, SIZE_[i], 0);
        }
    }
    if (edit) SendMessageA(boxes[1], EM_SETREADONLY, TRUE, 0);
    make("BUTTON", "Save", BS_DEFPUSHBUTTON | WS_TABSTOP, 305, 362, 100, 28, form, IDOK);
    EnableWindow(mainWin, FALSE);
    SetFocus(boxes[1]);
}

void addSamples() {
    const char* data[3][11] = {
        {"A","240001","Ali Raza","Ahmed Raza","20","M","CS","3","03001234567","ali@example.com","G-9, Islamabad"},
        {"A","240002","Sara Khan","Imran Khan","21","F","SE","5","03111234567","sara@example.com","F-10, Islamabad"},
        {"I","240003","Usman Tariq","Tariq Mehmood","23","M","EE","7","03211234567","usman@example.com","Saddar, Rawalpindi"}};
    for (auto& row : data) {
        Student s;
        for (int i = 0; i < 11; i++) s.f[i] = row[i];
        s.f[11] = today();
        if (!execute('A', s)) break;
    }
    refresh();
}

LRESULT CALLBACK mainProc(HWND h, UINT m, WPARAM w, LPARAM l) {
    if (m == WM_DESTROY) { PostQuitMessage(0); return 0; }
    if (m == WM_COMMAND) {
        int id = LOWORD(w), ev = HIWORD(w);
        if ((id == ID_SEARCH && ev == EN_CHANGE) || (id == ID_DEPT && ev == CBN_SELCHANGE) || id == ID_SORT) refresh();
        else if (id == ID_ADD) openForm(false);
        else if (id == ID_SAMPLE) addSamples();
        else if (id == ID_EDIT || id == ID_VIEW || id == ID_DEL) {
            int i = ListView_GetNextItem(list, -1, LVNI_SELECTED);
            if (i < 0) { say("Select a student first."); return 0; }
            editing = shown[i];
            if (id == ID_EDIT) openForm(true);
            else if (id == ID_VIEW) {
                string d;
                for (int k = 0; k < N; k++) d += string(LABEL[k]) + ": " + editing.f[k] + "\n";
                say(d);
            } else if (MessageBoxA(h, ("Delete " + editing.f[2] + " (" + editing.f[1] + ")?").c_str(),
                       "Delete student", MB_YESNO | MB_ICONWARNING) == IDYES && execute('D', editing)) {
                say("Student deleted."); refresh();
            }
        }
        return 0;
    }
    return DefWindowProcA(h, m, w, l);
}

int WINAPI WinMain(HINSTANCE inst, HINSTANCE, LPSTR, int show) {
    INITCOMMONCONTROLSEX icc = { sizeof icc, ICC_LISTVIEW_CLASSES };
    InitCommonControlsEx(&icc);
    asmDir = findAsm();
    WNDCLASSA wc = {};
    wc.hInstance = inst; wc.hCursor = LoadCursor(nullptr, IDC_ARROW);
    wc.hbrBackground = (HBRUSH)(COLOR_BTNFACE + 1);
    wc.lpfnWndProc = mainProc; wc.lpszClassName = "SmsMain"; RegisterClassA(&wc);
    wc.lpfnWndProc = formProc; wc.lpszClassName = "SmsForm"; RegisterClassA(&wc);
    mainWin = CreateWindowExA(0, "SmsMain", "Smart Student Management System",
        WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX, CW_USEDEFAULT, CW_USEDEFAULT,
        820, 540, nullptr, nullptr, inst, nullptr);
    make("STATIC", "Search ID or name", 0, 15, 18, 100, 20, mainWin);
    search = make("EDIT", "", WS_BORDER | WS_TABSTOP, 120, 15, 220, 23, mainWin, ID_SEARCH);
    deptBox = make("COMBOBOX", "", CBS_DROPDOWNLIST | WS_TABSTOP, 355, 15, 80, 200, mainWin, ID_DEPT);
    SendMessageA(deptBox, CB_ADDSTRING, 0, (LPARAM)"All");
    for (const char* d : DEPTS) SendMessageA(deptBox, CB_ADDSTRING, 0, (LPARAM)d);
    SendMessageA(deptBox, CB_SETCURSEL, 0, 0);
    sortBox = make("BUTTON", "Sort by ID", BS_AUTOCHECKBOX | WS_TABSTOP, 450, 17, 100, 20, mainWin, ID_SORT);
    list = make(WC_LISTVIEWA, "", LVS_REPORT | LVS_SINGLESEL | LVS_SHOWSELALWAYS | WS_BORDER | WS_TABSTOP,
                15, 50, 775, 370, mainWin);
    ListView_SetExtendedListViewStyle(list, LVS_EX_FULLROWSELECT | LVS_EX_GRIDLINES);
    const char* head[6] = {"ID","Name","Department","Semester","Phone","Status"};
    const int width[6] = {90,240,100,90,140,90};
    for (int c = 0; c < 6; c++) {
        LVCOLUMNA col = {};
        col.mask = LVCF_TEXT | LVCF_WIDTH; col.cx = width[c]; col.pszText = (LPSTR)head[c];
        SendMessageA(list, LVM_INSERTCOLUMNA, c, (LPARAM)&col);
    }
    stats = make("STATIC", "", 0, 15, 430, 775, 20, mainWin);
    const char* names[5] = {"Add student","Edit","View details","Delete","Add samples"};
    for (int i = 0; i < 5; i++)
        make("BUTTON", names[i], WS_TABSTOP, 15 + i * 125, 460, 115, 30, mainWin, ID_ADD + i);
    refresh();
    ShowWindow(mainWin, show);
    MSG msg;
    while (GetMessageA(&msg, nullptr, 0, 0) > 0) {
        HWND top = form ? form : mainWin;
        if (!IsDialogMessageA(top, &msg)) { TranslateMessage(&msg); DispatchMessageA(&msg); }
    }
    return 0;
}
