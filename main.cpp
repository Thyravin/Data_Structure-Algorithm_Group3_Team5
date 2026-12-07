// Stock Hub - Windows GUI (native Win32 + GDI, no extra libraries)
// Layout and features follow Stock_Hub.html:
//   Main Menu, Suppliers, Clients, Products, Stock In & Out,
//   Sales & Delivery, Statistics & Reports, Settings, Exit.
//
// Uses your existing product.cpp/.h and stock.cpp/.h unchanged
// (products = singly linked list, stock movements = doubly linked list).
//
// Build:
//   g++ gui_main.cpp product.cpp stock.cpp -o StockHub.exe -mwindows -lcomctl32 -lgdi32
//
// Data files (created next to the .exe, saved when you close the window):
//   suppliers.txt clients.txt products.txt movements.txt orders.txt
//   transactions.txt settings.txt

#ifdef UNICODE
#undef UNICODE
#endif
#ifdef _UNICODE
#undef _UNICODE
#endif
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <commctrl.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <functional>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

#include "stock.h"   // also includes product.h

#ifdef _MSC_VER
#pragma comment(lib, "comctl32.lib")
#pragma comment(lib, "gdi32.lib")
#pragma comment(linker, "\"/manifestdependency:type='win32' name='Microsoft.Windows.Common-Controls' version='6.0.0.0' processorArchitecture='*' publicKeyToken='6595b64144ccf1df' language='*'\"")
#endif

using namespace std;

// =====================================================================
//  Layout, colours, pages
// =====================================================================

static const int SIDE_W = 232;
static const int X0 = 262;          // left edge of content
static const int CW = 910;          // content width
static const int CH = 580;          // client height

static const COLORREF COL_NAVY   = RGB(20, 33, 61);
static const COLORREF COL_NAVSEL = RGB(58, 70, 100);
static const COLORREF COL_BG     = RGB(244, 246, 249);
static const COLORREF COL_TEXT   = RGB(20, 33, 61);
static const COLORREF COL_MUTED  = RGB(74, 84, 104);
static const COLORREF COL_BLUE   = RGB(29, 78, 216);
static const COLORREF COL_BLUEDK = RGB(23, 62, 175);
static const COLORREF COL_BORDER = RGB(221, 226, 234);
static const COLORREF COL_GRAY   = RGB(229, 231, 235);
static const COLORREF COL_GRAYDK = RGB(209, 213, 219);
static const COLORREF COL_RED    = RGB(251, 217, 217);
static const COLORREF COL_REDDK  = RGB(244, 190, 190);

enum { PG_MENU, PG_SUP, PG_CLI, PG_PRO, PG_STK, PG_SAL, PG_FIN, PG_STS, PG_STC, PG_SET, N_PAGES };
enum { N_NAV = 9 };

static const char* NAV_NAMES[N_NAV] = {
    "Main Menu", "1. Supplier Management", "2. Client Management", "3. Product Management",
    "4. Stock In & Out", "5. Sales & Delivery", "6. Statistics & Reports", "7. Settings", "8. Exit" };
static const int NAV_PAGE[N_NAV] = { PG_MENU, PG_SUP, PG_CLI, PG_PRO, PG_STK, PG_SAL, PG_FIN, PG_SET, -1 };
static const char* TITLES[N_PAGES] = {
    "Stock Hub", "Suppliers", "Client Management", "Products", "Stock In & Out",
    "Sales & Delivery", "Statistics & Reports", "Statistics & Reports",
    "Statistics & Reports", "Settings" };

static int navOf(int page) {
    if (page >= PG_FIN && page <= PG_STC) return 6;
    if (page == PG_SET) return 7;
    return page;
}

static const char* MENU_T[8] = {
    "1. Supplier Management", "2. Client Management", "3. Product Management",
    "4. Stock In & Out", "5. Sales & Delivery", "6. Statistics & Reports",
    "7. Settings", "8. Exit" };
static const char* MENU_D[8] = {
    "Add, View, Details, Search, Update, Delete, Sort, Filter, Activate/Deactivate",
    "Add, View, Details, Search, Update, Delete, Activate/Deactivate clients",
    "Add Product, View Products, Search Product, Sell to client, Restock from supplier",
    "Stock in, stock out, stock movement history, low stock",
    "Sale to customer, delivery status: pending, shipped, delivered, cancelled",
    "Income and outcome, supplier statistics, product statistics, active and inactive suppliers",
    "Application and database settings",
    "Close application" };
static const int MENU_PG[8] = { PG_SUP, PG_CLI, PG_PRO, PG_STK, PG_SAL, PG_FIN, PG_SET, -1 };

// =====================================================================
//  Data
// =====================================================================

struct Party { string id, name, email, phone, city; bool active; };
struct Order { string id, cid, pid; int qty; double price; string date, status; };
struct Txn   { string id, type, sid, cid, note; double amount; string date; };

static vector<Party> suppliers;
static vector<Party> clients;
static vector<Order> orders;
static vector<Txn> txns;
static string cur = "$";
static int curIndex = 0;
static const char* CURS[5] = { "$", "EUR ", "GBP ", "KHR ", "THB " };

// product.cpp calls these two functions
bool supplierIdExists(const string& id) {
    for (size_t i = 0; i < suppliers.size(); i++) if (suppliers[i].id == id) return true;
    return false;
}
bool clientIdExists(const string& id) {
    for (size_t i = 0; i < clients.size(); i++) if (clients[i].id == id) return true;
    return false;
}

static ProductManager pm;
static StockManager sm(&pm);

static HINSTANCE hInst;
static HWND hMain, hStatus, hCurCombo;
static HWND navBtn[N_NAV];
static HWND tabBtn[3];
static int curPage = 0;

static HFONT fUI, fBold, fTitle, fNum, fNav, fBrand;
static HBRUSH brNavy, brNavSel, brBg, brCard, brBlue, brBlueDk, brGray, brGrayDk, brRed, brRedDk, brBarRed;
static HPEN penBorder;

// ---------------- small helpers ----------------

static vector<string> split(const string& s, char d) {
    vector<string> r;
    string c;
    stringstream ss(s);
    while (getline(ss, c, d)) r.push_back(c);
    return r;
}

static string trim(const string& s) {
    size_t a = 0, b = s.length();
    while (a < b && (s[a] == ' ' || s[a] == '\t')) a++;
    while (b > a && (s[b - 1] == ' ' || s[b - 1] == '\t')) b--;
    return s.substr(a, b - a);
}

static bool noPipe(const string& s) { return s.find('|') == string::npos; }

static string num2(double v) {
    char b[64];
    snprintf(b, sizeof(b), "%.2f", v);
    return b;
}

static string fmtMoney(double v) {
    string s = num2(v);
    size_t dot = s.find('.');
    string ip = s.substr(0, dot), fp = s.substr(dot), out;
    int c = 0;
    for (int i = (int)ip.size() - 1; i >= 0; i--) {
        out.insert(out.begin(), ip[i]);
        if (++c % 3 == 0 && i > 0) out.insert(out.begin(), ',');
    }
    return cur + out + fp;
}

static bool parseQty(const string& s, int& q, bool allowZero = false) {
    if (s.empty() || s.length() > 9) return false;
    for (size_t i = 0; i < s.length(); i++) if (s[i] < '0' || s[i] > '9') return false;
    q = atoi(s.c_str());
    return allowZero ? q >= 0 : q > 0;
}

static bool parsePrice(const string& s, double& v) {
    if (s.empty()) return false;
    char* end = NULL;
    v = strtod(s.c_str(), &end);
    if (*end != 0) return false;
    return !(v != v || v < 0 || v > 1e12);
}

static string todayStr() { return getCurrentDate().substr(0, 10); }

static string idOf(const string& s) {
    size_t p = s.find(" - ");
    if (p != string::npos) return s.substr(0, p);
    p = s.find(' ');
    return p == string::npos ? s : s.substr(0, p);
}

template <class T>
static string nextId(char pre, const vector<T>& a) {
    int mx = 0;
    for (size_t i = 0; i < a.size(); i++) {
        int n = atoi(a[i].id.substr(1).c_str());
        if (n > mx) mx = n;
    }
    char b[16];
    snprintf(b, sizeof(b), "%c%03d", pre, mx + 1);
    return b;
}

static string supName(const string& id) {
    for (size_t i = 0; i < suppliers.size(); i++) if (suppliers[i].id == id) return suppliers[i].name;
    return "Unknown";
}
static string cliName(const string& id) {
    for (size_t i = 0; i < clients.size(); i++) if (clients[i].id == id) return clients[i].name;
    return "Unknown";
}
static string prodName(const string& id) {
    Product* p = pm.findProduct(id);
    return p ? p->name : "Deleted product";
}

static string getText(HWND h) {
    int n = GetWindowTextLengthA(h);
    string s(n + 1, '\0');
    GetWindowTextA(h, &s[0], n + 1);
    s.resize(n);
    return trim(s);
}

static void setStatus(const string& s) { SetWindowTextA(hStatus, s.c_str()); }

static bool confirmBox(const string& s) {
    return MessageBoxA(hMain, s.c_str(), "Please confirm", MB_YESNO | MB_ICONQUESTION) == IDYES;
}
static void infoBox(const string& s, const char* title = "Stock Hub") {
    MessageBoxA(hMain, s.c_str(), title, MB_OK | MB_ICONINFORMATION);
}
static void warnBox(const string& s) {
    MessageBoxA(hMain, s.c_str(), "Stock Hub", MB_OK | MB_ICONWARNING);
}

// ---------------- statistics helpers ----------------

static double stockValue() {
    double v = 0;
    for (Product* p = pm.getHead(); p; p = p->next) v += p->price * p->quantity;
    return v;
}
static int productCount() {
    int n = 0;
    for (Product* p = pm.getHead(); p; p = p->next) n++;
    return n;
}
static int totalUnits() {
    int n = 0;
    for (Product* p = pm.getHead(); p; p = p->next) n += p->quantity;
    return n;
}
static double sumTxn(const string& type) {
    double v = 0;
    for (size_t i = 0; i < txns.size(); i++) if (txns[i].type == type) v += txns[i].amount;
    return v;
}
static int activeCount(const vector<Party>& d) {
    int n = 0;
    for (size_t i = 0; i < d.size(); i++) if (d[i].active) n++;
    return n;
}
static int countOrders(const string& st) {
    int n = 0;
    for (size_t i = 0; i < orders.size(); i++) if (orders[i].status == st) n++;
    return n;
}

// =====================================================================
//  Saving / loading / sample data
// =====================================================================

static bool fileExists(const char* f) { ifstream in(f); return (bool)in; }

static void saveAll() {
    {
        ofstream f("suppliers.txt");
        for (size_t i = 0; i < suppliers.size(); i++) {
            const Party& p = suppliers[i];
            f << p.id << '|' << p.name << '|' << p.email << '|' << p.phone << '|' << p.city << '|' << (p.active ? 1 : 0) << '\n';
        }
    }
    {
        ofstream f("clients.txt");
        for (size_t i = 0; i < clients.size(); i++) {
            const Party& p = clients[i];
            f << p.id << '|' << p.name << '|' << p.email << '|' << p.phone << '|' << p.city << '|' << (p.active ? 1 : 0) << '\n';
        }
    }
    {
        ofstream f("orders.txt");
        for (size_t i = 0; i < orders.size(); i++) {
            const Order& o = orders[i];
            f << o.id << '|' << o.cid << '|' << o.pid << '|' << o.qty << '|' << num2(o.price) << '|' << o.date << '|' << o.status << '\n';
        }
    }
    {
        ofstream f("transactions.txt");
        for (size_t i = 0; i < txns.size(); i++) {
            const Txn& t = txns[i];
            f << t.id << '|' << t.type << '|' << t.sid << '|' << t.cid << '|' << t.note << '|' << num2(t.amount) << '|' << t.date << '\n';
        }
    }
    {
        ofstream f("settings.txt");
        f << curIndex << '\n';
    }
    pm.save();
    sm.save();
}

static void loadParties(const char* file, vector<Party>& d) {
    d.clear();
    ifstream f(file);
    string line;
    while (getline(f, line)) {
        vector<string> v = split(line, '|');
        if (v.size() < 6) continue;
        Party p;
        p.id = v[0]; p.name = v[1]; p.email = v[2]; p.phone = v[3]; p.city = v[4];
        p.active = (v[5] == "1");
        d.push_back(p);
    }
}

static void loadAll() {
    loadParties("suppliers.txt", suppliers);
    loadParties("clients.txt", clients);
    orders.clear();
    {
        ifstream f("orders.txt");
        string line;
        while (getline(f, line)) {
            vector<string> v = split(line, '|');
            if (v.size() < 7) continue;
            Order o;
            o.id = v[0]; o.cid = v[1]; o.pid = v[2]; o.qty = atoi(v[3].c_str());
            o.price = atof(v[4].c_str()); o.date = v[5]; o.status = v[6];
            orders.push_back(o);
        }
    }
    txns.clear();
    {
        ifstream f("transactions.txt");
        string line;
        while (getline(f, line)) {
            vector<string> v = split(line, '|');
            if (v.size() < 7) continue;
            Txn t;
            t.id = v[0]; t.type = v[1]; t.sid = v[2]; t.cid = v[3]; t.note = v[4];
            t.amount = atof(v[5].c_str()); t.date = v[6];
            txns.push_back(t);
        }
    }
    {
        ifstream f("settings.txt");
        int i = 0;
        if (f >> i && i >= 0 && i < 5) curIndex = i;
        cur = CURS[curIndex];
    }
    pm.load();
    sm.load();
}

static Party mkParty(const char* id, const char* n, const char* e, const char* ph, const char* c, bool a) {
    Party p;
    p.id = id; p.name = n; p.email = e; p.phone = ph; p.city = c; p.active = a;
    return p;
}

static void seedAll() {
    suppliers.clear(); clients.clear(); orders.clear(); txns.clear();
    suppliers.push_back(mkParty("S001", "Alpha Packaging", "sales@alpha.example", "+855 12 000 001", "Phnom Penh", true));
    suppliers.push_back(mkParty("S002", "Delta Logistics", "hello@delta.example", "+855 12 000 002", "Siem Reap", true));
    suppliers.push_back(mkParty("S003", "Sunrise Foods", "info@sunrise.example", "+855 12 000 003", "Battambang", false));
    clients.push_back(mkParty("C001", "Green Mart", "buy@greenmart.example", "+855 12 100 001", "Phnom Penh", true));
    clients.push_back(mkParty("C002", "Mekong Cafe", "order@mekong.example", "+855 12 100 002", "Siem Reap", true));

    Order o1 = { "O001", "C001", "P001", 200, 0.5, "2026-11-10", "delivered" };
    Order o2 = { "O002", "C002", "P003", 20, 22, "2026-11-20", "shipped" };
    Order o3 = { "O003", "C001", "P002", 50, 8, "2026-11-25", "pending" };
    orders.push_back(o1); orders.push_back(o2); orders.push_back(o3);

    Txn t1 = { "T001", "income", "", "", "Retail sales", 4200, "2026-11-02" };
    Txn t2 = { "T002", "outcome", "S001", "", "Packaging order", 1800, "2026-11-05" };
    Txn t3 = { "T003", "outcome", "S002", "", "Freight", 650, "2026-11-12" };
    Txn t4 = { "T004", "income", "", "", "Wholesale order", 3100, "2026-11-18" };
    txns.push_back(t1); txns.push_back(t2); txns.push_back(t3); txns.push_back(t4);

    {
        ofstream f("products.txt");
        f << "P001|Cardboard box|S001|0.4|5000\n";
        f << "P002|Pallet wrap|S001|6.2|800\n";
        f << "P003|Rice 25kg|S003|18|300\n";
    }
    {
        ofstream f("movements.txt");
        f << "M001|P001|IN|Adjustment|5000|2026-11-01 08:00\n";
        f << "M002|P002|IN|Adjustment|800|2026-11-01 08:00\n";
        f << "M003|P003|IN|Adjustment|300|2026-11-01 08:00\n";
    }
    pm.load();
    sm.load();
}

static void wipeAll() {
    suppliers.clear(); clients.clear(); orders.clear(); txns.clear();
    { ofstream f("products.txt"); }
    { ofstream f("movements.txt"); }
    pm.load();
    sm.load();
}

// =====================================================================
//  Fonts and controls
// =====================================================================

static HFONT makeFont(int height, int weight) {
    return CreateFontA(height, 0, 0, 0, weight, 0, 0, 0, DEFAULT_CHARSET,
                       OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, 5 /*CLEARTYPE*/,
                       DEFAULT_PITCH | FF_DONTCARE, "Segoe UI");
}

static HWND mkc(HWND parent, const char* cls, const char* text, DWORD style, int x, int y,
                int w, int h, DWORD ex = 0, int id = 0) {
    HWND c = CreateWindowExA(ex, cls, text, WS_CHILD | style, x, y, w, h, parent,
                             (HMENU)(INT_PTR)id, hInst, NULL);
    SendMessageA(c, WM_SETFONT, (WPARAM)fUI, TRUE);
    return c;
}
static HWND mk(const char* cls, const char* text, DWORD style, int x, int y,
               int w, int h, DWORD ex = 0, int id = 0) {
    return mkc(hMain, cls, text, style, x, y, w, h, ex, id);
}

struct Page {
    HWND list, list2, search, c1, c2;
    vector<HWND> ctrls;
    function<void()> refresh;
    Page() : list(NULL), list2(NULL), search(NULL), c1(NULL), c2(NULL) {}
};
static Page pages[N_PAGES];
static vector<function<void()> > actions;
static vector<int> btnStyle;          // 0 blue, 1 gray, 2 red

static HWND pEdit(Page& pg, int x, int y, int w) {
    HWND e = mk("EDIT", "", ES_AUTOHSCROLL, x, y, w, 28, WS_EX_CLIENTEDGE);
    pg.ctrls.push_back(e);
    return e;
}

static HWND pCombo(Page& pg, int x, int y, int w, const string& items) {
    HWND c = mk("COMBOBOX", "", CBS_DROPDOWNLIST | WS_VSCROLL, x, y, w, 220);
    vector<string> v = split(items, '|');
    for (size_t i = 0; i < v.size(); i++) SendMessageA(c, CB_ADDSTRING, 0, (LPARAM)v[i].c_str());
    SendMessageA(c, CB_SETCURSEL, 0, 0);
    pg.ctrls.push_back(c);
    return c;
}

// spec = "Name:width|Name:width|..."
static HWND pList(Page& pg, int x, int y, int w, int h, const string& spec) {
    HWND l = mk("SysListView32", "", LVS_REPORT | LVS_SINGLESEL | LVS_SHOWSELALWAYS,
                x, y, w, h, WS_EX_CLIENTEDGE);
    ListView_SetExtendedListViewStyle(l, LVS_EX_FULLROWSELECT | LVS_EX_GRIDLINES);
    vector<string> cols = split(spec, '|');
    for (size_t i = 0; i < cols.size(); i++) {
        vector<string> cw = split(cols[i], ':');
        LVCOLUMN c;
        ZeroMemory(&c, sizeof(c));
        c.mask = LVCF_TEXT | LVCF_WIDTH;
        c.pszText = (char*)cw[0].c_str();
        c.cx = atoi(cw[1].c_str());
        ListView_InsertColumn(l, (int)i, &c);
    }
    pg.ctrls.push_back(l);
    return l;
}

static void pBtn(Page& pg, const char* text, int x, int y, int w, int style, function<void()> fn) {
    int id = 1000 + (int)actions.size();
    actions.push_back(fn);
    btnStyle.push_back(style);
    pg.ctrls.push_back(mk("BUTTON", text, BS_OWNERDRAW, x, y, w, 34, 0, id));
}

static string selectedId(HWND list) {
    int i = ListView_GetNextItem(list, -1, LVNI_SELECTED);
    if (i < 0) return "";
    char buf[256];
    buf[0] = 0;
    ListView_GetItemText(list, i, 0, buf, 256);
    return buf;
}

static void fillList(HWND list, const vector<vector<string> >& rows) {
    ListView_DeleteAllItems(list);
    for (size_t i = 0; i < rows.size(); i++) {
        LVITEM it;
        ZeroMemory(&it, sizeof(it));
        it.mask = LVIF_TEXT;
        it.iItem = (int)i;
        it.pszText = (char*)rows[i][0].c_str();
        int idx = ListView_InsertItem(list, &it);
        for (size_t j = 1; j < rows[i].size(); j++)
            ListView_SetItemText(list, idx, (int)j, (char*)rows[i][j].c_str());
    }
}

static int comboSel(HWND c) {
    if (!c) return 0;
    int i = (int)SendMessageA(c, CB_GETCURSEL, 0, 0);
    return i < 0 ? 0 : i;
}

static void refreshAll() {
    for (int i = 0; i < N_PAGES; i++) if (pages[i].refresh) pages[i].refresh();
    InvalidateRect(hMain, NULL, TRUE);
}

// =====================================================================
//  Pop-up form dialog (like the modal forms in the HTML)
// =====================================================================

struct FField {
    string label;
    int kind;                 // 0 = text box, 1 = drop-down list
    vector<string> items;
    string value;             // initial value in, final value out
};

static FField ff(const char* label, int kind, const string& value = "",
                 const vector<string>& items = vector<string>()) {
    FField f;
    f.label = label; f.kind = kind; f.value = value; f.items = items;
    return f;
}

typedef function<string(vector<FField>&)> Validator;

struct DlgState {
    HWND hDlg, hErr;
    vector<HWND> h;
    vector<FField>* f;
    Validator validate;
    bool done, ok;
};
static DlgState gD;

static LRESULT CALLBACK DlgProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
    case WM_COMMAND: {
        int id = LOWORD(wp);
        if (id == 1) {                                   // OK
            for (size_t i = 0; i < gD.h.size(); i++) (*gD.f)[i].value = getText(gD.h[i]);
            string err = gD.validate ? gD.validate(*gD.f) : "";
            if (!err.empty()) { SetWindowTextA(gD.hErr, err.c_str()); return 0; }
            gD.ok = true;
            gD.done = true;
        } else if (id == 2) {                            // Cancel
            gD.done = true;
        }
        return 0;
    }
    case WM_CLOSE:
        gD.done = true;
        return 0;
    case WM_CTLCOLORSTATIC:
        SetBkMode((HDC)wp, TRANSPARENT);
        SetTextColor((HDC)wp, (HWND)lp == gD.hErr ? RGB(185, 28, 28) : COL_MUTED);
        return (LRESULT)brCard;
    }
    return DefWindowProcA(hwnd, msg, wp, lp);
}

// The validator runs when OK is pressed. Return "" to accept, or an error text to
// show inside the dialog. The validator may also do the real work (add a sale, ...).
static bool runForm(const string& title, vector<FField>& f, const string& okText, Validator v) {
    int n = (int)f.size();
    int cw = 420, chh = 18 + n * 58 + 34 + 52;
    DWORD st = WS_POPUP | WS_CAPTION | WS_SYSMENU;
    RECT r = { 0, 0, cw, chh };
    AdjustWindowRect(&r, st, FALSE);
    RECT pr;
    GetWindowRect(hMain, &pr);
    int w = r.right - r.left, h = r.bottom - r.top;
    int x = pr.left + ((pr.right - pr.left) - w) / 2;
    int y = pr.top + ((pr.bottom - pr.top) - h) / 2;

    gD.h.clear();
    gD.f = &f;
    gD.validate = v;
    gD.done = false;
    gD.ok = false;
    gD.hDlg = CreateWindowExA(WS_EX_DLGMODALFRAME | WS_EX_CONTROLPARENT, "StockHubDlg",
                              title.c_str(), st, x, y, w, h, hMain, NULL, hInst, NULL);

    for (int i = 0; i < n; i++) {
        int y0 = 18 + i * 58;
        mkc(gD.hDlg, "STATIC", f[i].label.c_str(), WS_VISIBLE | SS_LEFT, 20, y0, 380, 18);
        HWND c;
        if (f[i].kind == 1) {
            c = mkc(gD.hDlg, "COMBOBOX", "", WS_VISIBLE | WS_TABSTOP | CBS_DROPDOWNLIST | WS_VSCROLL,
                    20, y0 + 20, 380, 220);
            for (size_t k = 0; k < f[i].items.size(); k++)
                SendMessageA(c, CB_ADDSTRING, 0, (LPARAM)f[i].items[k].c_str());
            if (SendMessageA(c, CB_SELECTSTRING, (WPARAM)-1, (LPARAM)f[i].value.c_str()) < 0)
                SendMessageA(c, CB_SETCURSEL, 0, 0);
        } else {
            c = mkc(gD.hDlg, "EDIT", f[i].value.c_str(), WS_VISIBLE | WS_TABSTOP | ES_AUTOHSCROLL,
                    20, y0 + 20, 380, 28, WS_EX_CLIENTEDGE);
        }
        gD.h.push_back(c);
    }
    int yb = 18 + n * 58;
    gD.hErr = mkc(gD.hDlg, "STATIC", "", WS_VISIBLE | SS_LEFT, 20, yb, 380, 22);
    mkc(gD.hDlg, "BUTTON", okText.c_str(), WS_VISIBLE | WS_TABSTOP | BS_DEFPUSHBUTTON, 200, yb + 32, 95, 32, 0, 1);
    mkc(gD.hDlg, "BUTTON", "Cancel", WS_VISIBLE | WS_TABSTOP | BS_PUSHBUTTON, 305, yb + 32, 95, 32, 0, 2);

    EnableWindow(hMain, FALSE);
    ShowWindow(gD.hDlg, SW_SHOW);
    if (!gD.h.empty()) SetFocus(gD.h[0]);

    MSG m;
    while (!gD.done && GetMessageA(&m, NULL, 0, 0) > 0) {
        if (!IsDialogMessageA(gD.hDlg, &m)) {
            TranslateMessage(&m);
            DispatchMessageA(&m);
        }
    }
    EnableWindow(hMain, TRUE);
    DestroyWindow(gD.hDlg);
    SetForegroundWindow(hMain);
    return gD.ok;
}

// =====================================================================
//  Suppliers / Clients (same code, sup = true for suppliers)
// =====================================================================

static bool partyForm(const string& title, Party& p) {
    vector<FField> f;
    f.push_back(ff("Name", 0, p.name));
    f.push_back(ff("Email", 0, p.email));
    f.push_back(ff("Phone", 0, p.phone));
    f.push_back(ff("City", 0, p.city));
    bool ok = runForm(title, f, "Save", [](vector<FField>& v) -> string {
        if (!isValidText(v[0].value)) return "Name is required and cannot contain '|'.";
        for (int i = 1; i < 4; i++)
            if (!noPipe(v[i].value)) return "The character '|' is not allowed.";
        return "";
    });
    if (ok) { p.name = f[0].value; p.email = f[1].value; p.phone = f[2].value; p.city = f[3].value; }
    return ok;
}

static Party* findParty(vector<Party>& d, const string& id) {
    for (size_t i = 0; i < d.size(); i++) if (d[i].id == id) return &d[i];
    return NULL;
}

static void buildPartyPage(Page& pg, vector<Party>& data, bool sup) {
    Page* p = &pg;
    vector<Party>* d = &data;
    string what = sup ? "Supplier" : "Client";

    pg.search = pEdit(pg, X0, 76, sup ? 230 : 300);
    if (sup) {
        pg.c1 = pCombo(pg, X0 + 240, 76, 140, "All status|Active|Inactive");
        pg.c2 = pCombo(pg, X0 + 390, 76, 150, "Sort: Name|Sort: City|Sort: Newest");
    }
    pg.list = pList(pg, X0, 118, CW, 330, "ID:100|Name:360|City:250|Status:150");

    pg.refresh = [p, d]() {
        string k = toLower(getText(p->search));
        int flt = comboSel(p->c1), srt = comboSel(p->c2);
        vector<Party> a;
        for (size_t i = 0; i < d->size(); i++) {
            const Party& s = (*d)[i];
            if (flt == 1 && !s.active) continue;
            if (flt == 2 && s.active) continue;
            if (!k.empty() && toLower(s.name + s.id + s.city).find(k) == string::npos) continue;
            a.push_back(s);
        }
        stable_sort(a.begin(), a.end(), [srt](const Party& x, const Party& y) {
            if (srt == 0) return toLower(x.name) < toLower(y.name);
            if (srt == 1) return toLower(x.city) < toLower(y.city);
            return x.id > y.id;
        });
        vector<vector<string> > rows;
        for (size_t i = 0; i < a.size(); i++) {
            vector<string> r;
            r.push_back(a[i].id); r.push_back(a[i].name); r.push_back(a[i].city);
            r.push_back(a[i].active ? "Active" : "Inactive");
            rows.push_back(r);
        }
        fillList(p->list, rows);
    };

    string addText = "+ Add " + what;
    pBtn(pg, addText.c_str(), X0 + CW - 170, 74, 170, 0, [d, sup, what]() {
        Party np;
        if (!partyForm(sup ? "Add supplier" : "Add client", np)) return;
        np.id = nextId(sup ? 'S' : 'C', *d);
        np.active = true;
        d->push_back(np);
        refreshAll();
        setStatus(what + " added.");
    });

    pBtn(pg, "Details", X0, 460, 130, 1, [p, d, sup]() {
        string id = selectedId(p->list);
        Party* s = findParty(*d, id);
        if (!s) { warnBox("Select a row in the table first."); return; }
        string t = "ID: " + s->id + "\nName: " + s->name + "\nEmail: " + (s->email.empty() ? "-" : s->email) +
                   "\nPhone: " + (s->phone.empty() ? "-" : s->phone) + "\nCity: " + (s->city.empty() ? "-" : s->city) +
                   "\nStatus: " + (s->active ? "Active" : "Inactive") + "\n\n";
        if (sup) {
            int n = 0;
            string list;
            for (Product* pr = pm.getHead(); pr; pr = pr->next)
                if (pr->supplierId == id) { n++; list += "  - " + pr->name + "  (" + fmtMoney(pr->price) + ")\n"; }
            t += "Products (" + to_string(n) + "):\n" + (list.empty() ? "  None\n" : list);
        } else {
            int n = 0;
            double sum = 0;
            string list;
            for (size_t i = 0; i < txns.size(); i++)
                if (txns[i].cid == id) { n++; sum += txns[i].amount; list += "  - " + txns[i].note + "  (" + fmtMoney(txns[i].amount) + ")\n"; }
            t += "Purchases (" + to_string(n) + ") - " + fmtMoney(sum) + ":\n" + (list.empty() ? "  None\n" : list);
        }
        infoBox(t, sup ? "Supplier details" : "Client details");
    });

    pBtn(pg, "Edit", X0 + 138, 460, 130, 1, [p, d, sup, what]() {
        Party* s = findParty(*d, selectedId(p->list));
        if (!s) { warnBox("Select a row in the table first."); return; }
        Party np = *s;
        if (!partyForm(sup ? "Update supplier" : "Update client", np)) return;
        *s = np;
        refreshAll();
        setStatus(what + " updated.");
    });

    pBtn(pg, "Activate / Deactivate", X0 + 276, 460, 200, 1, [p, d, what]() {
        Party* s = findParty(*d, selectedId(p->list));
        if (!s) { warnBox("Select a row in the table first."); return; }
        s->active = !s->active;
        refreshAll();
        setStatus(what + " " + s->id + " is now " + (s->active ? "Active." : "Inactive."));
    });

    pBtn(pg, "Delete", X0 + 484, 460, 130, 2, [p, d, sup, what]() {
        string id = selectedId(p->list);
        Party* s = findParty(*d, id);
        if (!s) { warnBox("Select a row in the table first."); return; }
        string msg = sup ? "Delete this supplier and its products? This cannot be undone."
                         : "Delete this client?";
        if (!confirmBox(msg)) return;
        if (sup) {
            vector<string> ids;
            for (Product* pr = pm.getHead(); pr; pr = pr->next)
                if (pr->supplierId == id) ids.push_back(pr->id);
            for (size_t i = 0; i < ids.size(); i++) { string err; pm.deleteProduct(ids[i], err); }
        }
        for (size_t i = 0; i < d->size(); i++)
            if ((*d)[i].id == id) { d->erase(d->begin() + i); break; }
        refreshAll();
        setStatus(what + " deleted.");
    });
}

// =====================================================================
//  Products
// =====================================================================

static vector<string> supplierItems(bool withNone) {
    vector<string> it;
    if (withNone) it.push_back("None");
    for (size_t i = 0; i < suppliers.size(); i++) it.push_back(suppliers[i].id + " - " + suppliers[i].name);
    return it;
}
static vector<string> clientItems() {
    vector<string> it;
    for (size_t i = 0; i < clients.size(); i++)
        if (clients[i].active) it.push_back(clients[i].id + " - " + clients[i].name);
    return it;
}
static vector<string> productItems(bool onlyInStock) {
    vector<string> it;
    for (Product* p = pm.getHead(); p; p = p->next)
        if (!onlyInStock || p->quantity > 0)
            it.push_back(p->id + " - " + p->name + " (stock " + to_string(p->quantity) + ")");
    return it;
}

static void addProductAction() {
    if (suppliers.empty()) { warnBox("Add a supplier first."); return; }
    vector<FField> f;
    f.push_back(ff("Product name", 0));
    f.push_back(ff("Supplier", 1, "", supplierItems(false)));
    f.push_back(ff("Price", 0));
    f.push_back(ff("Quantity (opening stock)", 0, "0"));
    string newId;
    bool ok = runForm("Add product", f, "Add product", [&newId](vector<FField>& v) -> string {
        double price;
        int qty;
        if (!parsePrice(v[2].value, price)) return "Price must be a number (0 or more).";
        if (!parseQty(v[3].value, qty, true)) return "Quantity must be a whole number (0 or more).";
        string err;
        newId = pm.addProduct(v[0].value, idOf(v[1].value), price, err);
        if (newId.empty()) return err;
        if (qty > 0) sm.stockIn(newId, qty, "Adjustment", err);
        return "";
    });
    if (ok) { refreshAll(); setStatus("Product added. ID = " + newId); }
}

static bool saleForm(const string& fixedPid) {
    vector<string> clItems = clientItems();
    if (clItems.empty()) { warnBox("Add an active client first."); return false; }
    vector<string> prItems = productItems(true);
    if (fixedPid.empty() && prItems.empty()) { warnBox("No products in stock."); return false; }
    if (!fixedPid.empty()) {
        Product* p = pm.findProduct(fixedPid);
        if (!p) return false;
        if (p->quantity < 1) { warnBox("This product is out of stock."); return false; }
    }
    vector<FField> f;
    f.push_back(ff("Customer", 1, "", clItems));
    if (fixedPid.empty()) f.push_back(ff("Product", 1, "", prItems));
    f.push_back(ff("Quantity", 0, "1"));
    Product* fp = fixedPid.empty() ? NULL : pm.findProduct(fixedPid);
    f.push_back(ff(fixedPid.empty() ? "Unit price (leave empty = list price)" : "Unit price", 0,
                   fp ? num2(fp->price) : ""));
    int off = fixedPid.empty() ? 1 : 0;
    string title = fixedPid.empty() ? "New sale to customer" : "Sell " + fp->name + " to client";
    bool ok = runForm(title, f, "Record sale", [fixedPid, off](vector<FField>& v) -> string {
        string pid = fixedPid.empty() ? idOf(v[1].value) : fixedPid;
        Product* p = pm.findProduct(pid);
        if (!p) return "Product not found.";
        int qty;
        if (!parseQty(v[1 + off].value, qty)) return "Quantity must be a whole number greater than 0.";
        double price = p->price;
        if (!(v[2 + off].value.empty() && fixedPid.empty()) && !parsePrice(v[2 + off].value, price))
            return "Unit price must be a number (0 or more).";
        string err;
        if (!sm.stockOut(pid, qty, "Sale", err)) return err;
        Order o;
        o.id = nextId('O', orders);
        o.cid = idOf(v[0].value);
        o.pid = pid; o.qty = qty; o.price = price; o.date = todayStr(); o.status = "pending";
        orders.push_back(o);
        return "";
    });
    return ok;
}

static void restockAction(const string& pid) {
    Product* p = pm.findProduct(pid);
    if (!p) { warnBox("Select a product in the table first."); return; }
    vector<FField> f;
    f.push_back(ff("Quantity", 0, "1"));
    f.push_back(ff("Unit cost", 0, num2(p->price)));
    bool ok = runForm("Restock " + p->name + " (from " + supName(p->supplierId) + ")", f, "Record purchase",
        [pid](vector<FField>& v) -> string {
            int qty;
            double cost;
            if (!parseQty(v[0].value, qty)) return "Quantity must be a whole number greater than 0.";
            if (!parsePrice(v[1].value, cost)) return "Unit cost must be a number (0 or more).";
            string err;
            if (!sm.stockIn(pid, qty, "Purchase", err)) return err;
            Product* pr = pm.findProduct(pid);
            Txn t;
            t.id = nextId('T', txns);
            t.type = "outcome"; t.sid = pr ? pr->supplierId : ""; t.cid = "";
            t.note = "Restock " + to_string(qty) + " x " + (pr ? pr->name : pid);
            t.amount = qty * cost; t.date = todayStr();
            txns.push_back(t);
            return "";
        });
    if (ok) { refreshAll(); setStatus("Restock recorded."); }
}

static void buildProductPage(Page& pg) {
    Page* p = &pg;
    pg.search = pEdit(pg, X0, 76, 300);
    pg.list = pList(pg, X0, 118, CW, 330, "ID:90|Product:280|Supplier:260|Price:130|Qty:120");

    pg.refresh = [p]() {
        string k = toLower(getText(p->search));
        vector<vector<string> > rows;
        for (Product* pr = pm.getHead(); pr; pr = pr->next) {
            if (!k.empty() && toLower(pr->name + pr->id + supName(pr->supplierId) + pr->supplierId).find(k) == string::npos)
                continue;
            vector<string> r;
            r.push_back(pr->id); r.push_back(pr->name); r.push_back(supName(pr->supplierId));
            r.push_back(fmtMoney(pr->price)); r.push_back(to_string(pr->quantity));
            rows.push_back(r);
        }
        fillList(p->list, rows);
    };

    pBtn(pg, "+ Add Product", X0 + CW - 170, 74, 170, 0, []() { addProductAction(); });
    pBtn(pg, "Sell to client", X0, 460, 160, 1, [p]() {
        string id = selectedId(p->list);
        if (id.empty()) { warnBox("Select a product in the table first."); return; }
        if (saleForm(id)) { refreshAll(); setStatus("Sale recorded (delivery: pending)."); }
    });
    pBtn(pg, "Restock", X0 + 168, 460, 130, 1, [p]() { restockAction(selectedId(p->list)); });
    pBtn(pg, "Delete", X0 + 306, 460, 130, 2, [p]() {
        string id = selectedId(p->list);
        if (!pm.findProduct(id)) { warnBox("Select a product in the table first."); return; }
        if (!confirmBox("Delete this product?")) return;
        string err;
        if (pm.deleteProduct(id, err)) { refreshAll(); setStatus("Product deleted."); }
        else warnBox(err);
    });
}

// =====================================================================
//  Stock In & Out
// =====================================================================

static void stockMoveAction(bool in) {
    vector<string> items = productItems(false);
    if (items.empty()) { warnBox("Add a product first."); return; }
    vector<string> reasons;
    if (in) { reasons.push_back("Purchase"); reasons.push_back("Return"); reasons.push_back("Adjustment"); }
    else    { reasons.push_back("Sale"); reasons.push_back("Damaged/Lost"); reasons.push_back("Adjustment"); }
    vector<FField> f;
    f.push_back(ff("Product", 1, "", items));
    f.push_back(ff("Quantity", 0));
    f.push_back(ff("Reason", 1, "", reasons));
    bool ok = runForm(in ? "Stock in" : "Stock out", f, "Save", [in](vector<FField>& v) -> string {
        int qty;
        if (!parseQty(v[1].value, qty)) return "Quantity must be a whole number greater than 0.";
        string err;
        string pid = idOf(v[0].value);
        bool r = in ? sm.stockIn(pid, qty, v[2].value, err) : sm.stockOut(pid, qty, v[2].value, err);
        return r ? "" : err;
    });
    if (ok) { refreshAll(); setStatus(in ? "Stock in recorded." : "Stock out recorded."); }
}

static void buildStockPage(Page& pg) {
    Page* p = &pg;
    pg.list = pList(pg, X0, 244, 420, 290, "Product:150|Supplier:120|In stock:70|Status:80");
    pg.list2 = pList(pg, X0 + 434, 244, 476, 290, "Date:130|Product:120|Type:80|Qty:60|Reason:80");

    pg.refresh = [p]() {
        vector<vector<string> > rows;
        for (Product* pr = pm.getHead(); pr; pr = pr->next) {
            vector<string> r;
            r.push_back(pr->name); r.push_back(supName(pr->supplierId)); r.push_back(to_string(pr->quantity));
            r.push_back(pr->quantity < 1 ? "Out of stock" : pr->quantity < 100 ? "Low" : "OK");
            rows.push_back(r);
        }
        fillList(p->list, rows);
        rows.clear();
        for (Movement* m = sm.getTail(); m; m = m->prev) {          // newest first
            vector<string> r;
            r.push_back(m->date); r.push_back(prodName(m->productId));
            r.push_back(m->type == "IN" ? "Stock in" : "Stock out");
            r.push_back(to_string(m->qty)); r.push_back(m->reason);
            rows.push_back(r);
        }
        fillList(p->list2, rows);
    };

    pBtn(pg, "+ Stock In", X0, 172, 150, 0, []() { stockMoveAction(true); });
    pBtn(pg, "- Stock Out", X0 + 158, 172, 150, 1, []() { stockMoveAction(false); });
}

// =====================================================================
//  Sales & Delivery
// =====================================================================

static Order* findOrder(const string& id) {
    for (size_t i = 0; i < orders.size(); i++) if (orders[i].id == id) return &orders[i];
    return NULL;
}

static void buildSalesPage(Page& pg) {
    Page* p = &pg;
    pg.c1 = pCombo(pg, X0, 172, 240, "All delivery statuses|Pending|Shipped|Delivered|Cancelled");
    pg.list = pList(pg, X0, 214, CW, 250, "Sale:80|Date:110|Customer:180|Product:190|Qty:70|Total:130|Delivery:130");

    pg.refresh = [p]() {
        static const char* names[5] = { "", "pending", "shipped", "delivered", "cancelled" };
        int flt = comboSel(p->c1);
        vector<Order> a;
        for (size_t i = 0; i < orders.size(); i++)
            if (flt == 0 || orders[i].status == names[flt]) a.push_back(orders[i]);
        stable_sort(a.begin(), a.end(), [](const Order& x, const Order& y) {
            if (x.date != y.date) return x.date > y.date;
            return x.id > y.id;
        });
        vector<vector<string> > rows;
        for (size_t i = 0; i < a.size(); i++) {
            vector<string> r;
            string st = a[i].status;
            st[0] = (char)toupper(st[0]);
            r.push_back(a[i].id); r.push_back(a[i].date); r.push_back(cliName(a[i].cid));
            r.push_back(prodName(a[i].pid)); r.push_back(to_string(a[i].qty));
            r.push_back(fmtMoney(a[i].qty * a[i].price)); r.push_back(st);
            rows.push_back(r);
        }
        fillList(p->list, rows);
    };

    pBtn(pg, "+ New Sale", X0 + CW - 170, 170, 170, 0, []() {
        if (saleForm("")) { refreshAll(); setStatus("Sale recorded (delivery: pending)."); }
    });

    pBtn(pg, "Mark shipped", X0, 476, 160, 1, [p]() {
        Order* o = findOrder(selectedId(p->list));
        if (!o) { warnBox("Select a sale in the table first."); return; }
        if (o->status != "pending") { warnBox("Only pending sales can be marked as shipped."); return; }
        o->status = "shipped";
        refreshAll();
        setStatus("Sale " + o->id + " marked as shipped.");
    });

    pBtn(pg, "Mark delivered", X0 + 168, 476, 160, 1, [p]() {
        Order* o = findOrder(selectedId(p->list));
        if (!o) { warnBox("Select a sale in the table first."); return; }
        if (o->status != "shipped") { warnBox("Only shipped sales can be marked as delivered."); return; }
        o->status = "delivered";
        Txn t;
        t.id = nextId('T', txns);
        t.type = "income"; t.sid = ""; t.cid = o->cid;
        t.note = "Sale " + o->id + ": " + to_string(o->qty) + " x " + prodName(o->pid);
        t.amount = o->qty * o->price; t.date = todayStr();
        txns.push_back(t);
        refreshAll();
        setStatus("Sale " + o->id + " delivered. Income recorded.");
    });

    pBtn(pg, "Cancel sale", X0 + 336, 476, 140, 2, [p]() {
        Order* o = findOrder(selectedId(p->list));
        if (!o) { warnBox("Select a sale in the table first."); return; }
        if (o->status != "pending" && o->status != "shipped") { warnBox("Only pending or shipped sales can be cancelled."); return; }
        if (!confirmBox("Cancel this sale and return the stock?")) return;
        o->status = "cancelled";
        string err;
        sm.stockIn(o->pid, o->qty, "Return", err);
        refreshAll();
        setStatus("Sale " + o->id + " cancelled and stock returned.");
    });
}

// =====================================================================
//  Statistics & Reports (3 sub-pages) and transactions
// =====================================================================

static void addTxnAction() {
    vector<FField> f;
    vector<string> typeItems;
    typeItems.push_back("Income"); typeItems.push_back("Outcome");
    f.push_back(ff("Type", 1, "", typeItems));
    f.push_back(ff("Supplier (optional)", 1, "", supplierItems(true)));
    f.push_back(ff("Description", 0));
    f.push_back(ff("Amount", 0));
    f.push_back(ff("Date (YYYY-MM-DD)", 0, todayStr()));
    bool ok = runForm("Add transaction", f, "Save", [](vector<FField>& v) -> string {
        double amt;
        if (!isValidText(v[2].value)) return "Description is required and cannot contain '|'.";
        if (!parsePrice(v[3].value, amt) || amt <= 0) return "Amount must be a number greater than 0.";
        const string& d = v[4].value;
        bool good = d.length() == 10 && d[4] == '-' && d[7] == '-';
        for (size_t i = 0; good && i < d.length(); i++)
            if (i != 4 && i != 7 && (d[i] < '0' || d[i] > '9')) good = false;
        if (!good) return "Date must look like 2026-12-31.";
        Txn t;
        t.id = nextId('T', txns);
        t.type = (v[0].value == "Income") ? "income" : "outcome";
        t.sid = (v[1].value == "None") ? "" : idOf(v[1].value);
        t.cid = ""; t.note = v[2].value; t.amount = amt; t.date = d;
        txns.push_back(t);
        return "";
    });
    if (ok) { refreshAll(); setStatus("Transaction added."); }
}

static void buildFinancePage(Page& pg) {
    Page* p = &pg;
    pg.list = pList(pg, X0, 334, CW, 170, "ID:60|Date:110|Type:90|Description:280|Supplier / Client:210|Amount:140");

    pg.refresh = [p]() {
        vector<Txn> a = txns;
        stable_sort(a.begin(), a.end(), [](const Txn& x, const Txn& y) { return x.date > y.date; });
        vector<vector<string> > rows;
        for (size_t i = 0; i < a.size(); i++) {
            vector<string> r;
            string who = !a[i].sid.empty() ? supName(a[i].sid) : !a[i].cid.empty() ? cliName(a[i].cid) : "-";
            r.push_back(a[i].id); r.push_back(a[i].date);
            r.push_back(a[i].type == "income" ? "Income" : "Outcome");
            r.push_back(a[i].note); r.push_back(who); r.push_back(fmtMoney(a[i].amount));
            rows.push_back(r);
        }
        fillList(p->list, rows);
    };

    pBtn(pg, "+ Add transaction", X0, 514, 190, 0, []() { addTxnAction(); });
    pBtn(pg, "Delete", X0 + 198, 514, 130, 2, [p]() {
        string id = selectedId(p->list);
        size_t idx = txns.size();
        for (size_t i = 0; i < txns.size(); i++) if (txns[i].id == id) idx = i;
        if (idx == txns.size()) { warnBox("Select a transaction in the table first."); return; }
        if (!confirmBox("Delete this transaction?")) return;
        txns.erase(txns.begin() + idx);
        refreshAll();
        setStatus("Transaction deleted.");
    });
}

// =====================================================================
//  Settings
// =====================================================================

static void buildSettingsPage(Page& pg) {
    hCurCombo = pCombo(pg, X0 + 22, 150, 200, "$ (Dollar)|EUR|GBP|KHR|THB");
    SendMessageA(hCurCombo, CB_SETCURSEL, curIndex, 0);

    pBtn(pg, "Restore sample data", X0 + 22, 340, 200, 1, []() {
        if (!confirmBox("Replace all current data with the sample data?")) return;
        seedAll();
        refreshAll();
        setStatus("Sample data restored.");
    });
    pBtn(pg, "Delete all data", X0 + 232, 340, 170, 2, []() {
        if (!confirmBox("Delete all suppliers, clients, products and sales? This cannot be undone.")) return;
        wipeAll();
        refreshAll();
        setStatus("All data deleted.");
    });
}

// =====================================================================
//  Painting
// =====================================================================

static void txt(HDC dc, HFONT f, COLORREF c, int x, int y, const string& s) {
    SelectObject(dc, f);
    SetTextColor(dc, c);
    TextOutA(dc, x, y, s.c_str(), (int)s.size());
}

static void paintCard(HDC dc, int x, int y, int w, int h) {
    SelectObject(dc, brCard);
    SelectObject(dc, penBorder);
    RoundRect(dc, x, y, x + w, y + h, 14, 14);
}

typedef pair<string, string> Stat;
static Stat S2(const string& a, const string& b) { return make_pair(a, b); }

static void statCards(HDC dc, int y, const vector<Stat>& c, int h = 84) {
    int n = (int)c.size();
    int w = (CW - (n - 1) * 14) / n;
    for (int i = 0; i < n; i++) {
        int x = X0 + i * (w + 14);
        paintCard(dc, x, y, w, h);
        txt(dc, fNum, COL_TEXT, x + 18, y + 12, c[i].first);
        txt(dc, fUI, COL_MUTED, x + 18, y + h - 30, c[i].second);
    }
}

static void barRow(HDC dc, int x, int y, int labelW, const string& label, double val, double mx,
                   const string& valText, HBRUSH br, int maxW) {
    RECT lr = { x, y, x + labelW - 8, y + 22 };
    SelectObject(dc, fUI);
    SetTextColor(dc, COL_TEXT);
    DrawTextA(dc, label.c_str(), -1, &lr, DT_SINGLELINE | DT_VCENTER | DT_END_ELLIPSIS | DT_NOPREFIX);
    int w = mx > 0 ? (int)(val * maxW / mx) : 0;
    if (w < 4) w = 4;
    SelectObject(dc, br);
    SelectObject(dc, GetStockObject(NULL_PEN));
    RoundRect(dc, x + labelW, y + 5, x + labelW + w, y + 17, 10, 10);
    txt(dc, fBold, COL_TEXT, x + labelW + w + 12, y + 1, valText);
}

static RECT menuRect(int i) {
    int w = (CW - 28) / 3;
    RECT r;
    r.left = X0 + (i % 3) * (w + 14);
    r.top = 104 + (i / 3) * 126;
    r.right = r.left + w;
    r.bottom = r.top + 112;
    return r;
}

static int menuHit(int mx, int my) {
    for (int i = 0; i < 8; i++) {
        RECT r = menuRect(i);
        if (mx >= r.left && mx < r.right && my >= r.top && my < r.bottom) return i;
    }
    return -1;
}

static void paintMenu(HDC dc) {
    txt(dc, fUI, COL_MUTED, X0, 66, "MAIN MENU");
    for (int i = 0; i < 8; i++) {
        RECT r = menuRect(i);
        paintCard(dc, r.left, r.top, r.right - r.left, r.bottom - r.top);
        txt(dc, fBold, COL_TEXT, r.left + 18, r.top + 16, MENU_T[i]);
        RECT d = { r.left + 18, r.top + 46, r.right - 18, r.bottom - 8 };
        SelectObject(dc, fUI);
        SetTextColor(dc, COL_MUTED);
        DrawTextA(dc, MENU_D[i], -1, &d, DT_WORDBREAK | DT_NOPREFIX);
    }
}

static void paintStockCards(HDC dc) {
    int tin = 0, tout = 0, low = 0;
    for (Movement* m = sm.getHead(); m; m = m->next) {
        if (m->type == "IN") tin += m->qty; else tout += m->qty;
    }
    for (Product* p = pm.getHead(); p; p = p->next) if (p->quantity < 100) low++;
    vector<Stat> c;
    c.push_back(S2(to_string(tin), "Total stock in (units)"));
    c.push_back(S2(to_string(tout), "Total stock out (units)"));
    c.push_back(S2(to_string(totalUnits()), "Current stock (units)"));
    c.push_back(S2(to_string(low), "Low stock products (under 100)"));
    statCards(dc, 76, c);
    txt(dc, fBold, COL_TEXT, X0, 218, "Current stock");
    txt(dc, fBold, COL_TEXT, X0 + 434, 218, "Stock movements");
}

static void paintSalesCards(HDC dc) {
    double v = 0;
    for (size_t i = 0; i < orders.size(); i++) if (orders[i].status == "delivered") v += orders[i].qty * orders[i].price;
    vector<Stat> c;
    c.push_back(S2(to_string(countOrders("pending")), "Pending"));
    c.push_back(S2(to_string(countOrders("shipped")), "Shipped"));
    c.push_back(S2(to_string(countOrders("delivered")), "Delivered"));
    c.push_back(S2(fmtMoney(v), "Delivered sales value"));
    statCards(dc, 76, c);
}

static void paintFinance(HDC dc) {
    double inc = sumTxn("income"), out = sumTxn("outcome"), net = inc - out;
    vector<Stat> c;
    c.push_back(S2(fmtMoney(inc), "Total income"));
    c.push_back(S2(fmtMoney(out), "Total outcome (money spent)"));
    c.push_back(S2(string(net < 0 ? "-" : "") + fmtMoney(fabs(net)), net < 0 ? "Net balance (loss)" : "Net balance (profit)"));
    statCards(dc, 122, c);
    paintCard(dc, X0, 218, CW, 104);
    double mx = max(max(inc, out), 1.0);
    int maxW = CW - 44 - 90 - 170;
    barRow(dc, X0 + 22, 232, 90, "Income", inc, mx, fmtMoney(inc), brBlue, maxW);
    barRow(dc, X0 + 22, 270, 90, "Outcome", out, mx, fmtMoney(out), brBarRed, maxW);
}

static void paintSupStats(HDC dc) {
    int total = (int)suppliers.size(), act = activeCount(suppliers);
    vector<Stat> c;
    c.push_back(S2(to_string(total), "Total suppliers"));
    c.push_back(S2(to_string(act), "Active suppliers"));
    c.push_back(S2(to_string(total - act), "Inactive suppliers"));
    c.push_back(S2(to_string(productCount()), "Products"));
    c.push_back(S2(fmtMoney(stockValue()), "Stock value"));
    statCards(dc, 122, c);

    paintCard(dc, X0, 218, CW, 196);
    txt(dc, fBold, COL_TEXT, X0 + 22, 232, "Products per supplier");
    if (suppliers.empty()) {
        txt(dc, fUI, COL_MUTED, X0 + 22, 268, "No suppliers yet.");
    } else {
        vector<int> cnt(suppliers.size(), 0);
        int mx = 1;
        for (size_t i = 0; i < suppliers.size(); i++) {
            for (Product* p = pm.getHead(); p; p = p->next) if (p->supplierId == suppliers[i].id) cnt[i]++;
            if (cnt[i] > mx) mx = cnt[i];
        }
        int shown = (int)suppliers.size() < 5 ? (int)suppliers.size() : 5;
        for (int i = 0; i < shown; i++)
            barRow(dc, X0 + 22, 266 + i * 28, 170, suppliers[i].name, cnt[i], mx, to_string(cnt[i]), brBlue, CW - 44 - 170 - 60);
        if ((int)suppliers.size() > shown)
            txt(dc, fUI, COL_MUTED, X0 + 22, 266 + shown * 28, "+ " + to_string((int)suppliers.size() - shown) + " more suppliers");
    }

    // active / inactive lists
    int hw = (CW - 14) / 2;
    for (int k = 0; k < 2; k++) {
        bool wantActive = (k == 0);
        int x = X0 + k * (hw + 14);
        paintCard(dc, x, 428, hw, 124);
        vector<string> names;
        for (size_t i = 0; i < suppliers.size(); i++) if (suppliers[i].active == wantActive) names.push_back(suppliers[i].name);
        txt(dc, fBold, COL_TEXT, x + 18, 440, string(wantActive ? "Active (" : "Inactive (") + to_string((int)names.size()) + ")");
        if (names.empty()) txt(dc, fUI, COL_MUTED, x + 18, 470, "None");
        for (size_t i = 0; i < names.size() && i < 3; i++) txt(dc, fUI, COL_TEXT, x + 18, 468 + (int)i * 22, "- " + names[i]);
        if (names.size() > 3) txt(dc, fUI, COL_MUTED, x + 18, 534, "+ " + to_string((int)names.size() - 3) + " more");
    }
}

static void paintCliProdStats(HDC dc) {
    double sales = 0;
    for (size_t i = 0; i < txns.size(); i++) if (!txns[i].cid.empty()) sales += txns[i].amount;
    txt(dc, fBold, COL_TEXT, X0, 122, "Client statistics");
    vector<Stat> c;
    c.push_back(S2(to_string((int)clients.size()), "Total clients"));
    c.push_back(S2(to_string(activeCount(clients)), "Active clients"));
    c.push_back(S2(fmtMoney(sales), "Sales to clients"));
    c.push_back(S2(to_string(countOrders("pending") + countOrders("shipped")), "Orders not yet delivered"));
    statCards(dc, 148, c);

    int n = productCount();
    double sumP = 0, best = -1;
    string bestName = "-";
    for (Product* p = pm.getHead(); p; p = p->next) {
        sumP += p->price;
        if (p->price * p->quantity > best) { best = p->price * p->quantity; bestName = p->name; }
    }
    txt(dc, fBold, COL_TEXT, X0, 256, "Product statistics");
    vector<Stat> d;
    d.push_back(S2(to_string(totalUnits()), "Total units in stock"));
    d.push_back(S2(fmtMoney(n ? sumP / n : 0), "Average product price"));
    d.push_back(S2(bestName, "Highest stock value"));
    statCards(dc, 282, d);
}

static void paintSettings(HDC dc) {
    paintCard(dc, X0, 76, CW, 130);
    txt(dc, fBold, COL_TEXT, X0 + 22, 92, "Application settings");
    txt(dc, fUI, COL_MUTED, X0 + 22, 126, "Currency symbol");
    paintCard(dc, X0, 230, CW, 180);
    txt(dc, fBold, COL_TEXT, X0 + 22, 246, "Database settings");
    txt(dc, fUI, COL_MUTED, X0 + 22, 280, "Storage: text files in the program folder (suppliers.txt, clients.txt,");
    txt(dc, fUI, COL_MUTED, X0 + 22, 302, "products.txt, movements.txt, orders.txt, transactions.txt).");
    txt(dc, fUI, COL_MUTED, X0 + 22, 324, to_string((int)suppliers.size()) + " suppliers, " + to_string((int)clients.size()) +
        " clients, " + to_string(productCount()) + " products.");
}

static void paintPage(HDC dc) {
    switch (curPage) {
    case PG_MENU: paintMenu(dc); break;
    case PG_STK: paintStockCards(dc); break;
    case PG_SAL: paintSalesCards(dc); break;
    case PG_FIN: paintFinance(dc); break;
    case PG_STS: paintSupStats(dc); break;
    case PG_STC: paintCliProdStats(dc); break;
    case PG_SET: paintSettings(dc); break;
    }
}

static void drawButton(DRAWITEMSTRUCT* d) {
    char t[64];
    GetWindowTextA(d->hwndItem, t, 64);
    HDC dc = d->hDC;
    RECT r = d->rcItem;
    SetBkMode(dc, TRANSPARENT);
    bool down = (d->itemState & ODS_SELECTED) != 0;

    if (d->CtlID >= 100 && d->CtlID < 100 + N_NAV) {            // sidebar item
        bool on = ((int)d->CtlID - 100 == navOf(curPage));
        FillRect(dc, &r, brNavy);
        if (on) {
            SelectObject(dc, brNavSel);
            SelectObject(dc, GetStockObject(NULL_PEN));
            RoundRect(dc, r.left, r.top, r.right, r.bottom, 12, 12);
        }
        SelectObject(dc, on ? fBold : fUI);
        SetTextColor(dc, RGB(229, 233, 242));
        RECT tr = r;
        tr.left += 14;
        DrawTextA(dc, t, -1, &tr, DT_SINGLELINE | DT_VCENTER | DT_LEFT | DT_NOPREFIX);
        return;
    }

    int style = 0;
    COLORREF tc = RGB(255, 255, 255);
    if (d->CtlID >= 200 && d->CtlID < 203) {                    // statistics tabs
        style = ((int)d->CtlID - 200 == curPage - PG_FIN) ? 0 : 1;
    } else if (d->CtlID >= 1000 && d->CtlID - 1000 < btnStyle.size()) {
        style = btnStyle[d->CtlID - 1000];
    }
    HBRUSH br = brBlue;
    if (style == 0) { br = down ? brBlueDk : brBlue; }
    else if (style == 1) { br = down ? brGrayDk : brGray; tc = RGB(55, 65, 81); }
    else { br = down ? brRedDk : brRed; tc = RGB(127, 29, 29); }

    FillRect(dc, &r, brBg);
    SelectObject(dc, br);
    SelectObject(dc, GetStockObject(NULL_PEN));
    RoundRect(dc, r.left, r.top, r.right, r.bottom, 12, 12);
    SelectObject(dc, fBold);
    SetTextColor(dc, tc);
    DrawTextA(dc, t, -1, &r, DT_SINGLELINE | DT_VCENTER | DT_CENTER | DT_NOPREFIX);
}

// =====================================================================
//  Window
// =====================================================================

static void showPage(int index) {
    curPage = index;
    for (int i = 0; i < N_PAGES; i++)
        for (size_t j = 0; j < pages[i].ctrls.size(); j++)
            ShowWindow(pages[i].ctrls[j], i == index ? SW_SHOW : SW_HIDE);
    bool inStats = (index >= PG_FIN && index <= PG_STC);
    for (int i = 0; i < 3; i++) ShowWindow(tabBtn[i], inStats ? SW_SHOW : SW_HIDE);
    setStatus("");
    refreshAll();
    for (int i = 0; i < N_NAV; i++) InvalidateRect(navBtn[i], NULL, TRUE);
    for (int i = 0; i < 3; i++) InvalidateRect(tabBtn[i], NULL, TRUE);
}

static void navClick(int i) {
    if (i == N_NAV - 1) PostMessageA(hMain, WM_CLOSE, 0, 0);       // Exit
    else showPage(NAV_PAGE[i]);
}

static LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
    case WM_CREATE: {
        hMain = hwnd;
        for (int i = 0; i < N_NAV; i++) {
            int y = (i == N_NAV - 1) ? CH - 60 : 76 + i * 46;
            navBtn[i] = CreateWindowExA(0, "BUTTON", NAV_NAMES[i], WS_CHILD | WS_VISIBLE | BS_OWNERDRAW,
                                        12, y, SIDE_W - 24, 40, hwnd, (HMENU)(INT_PTR)(100 + i), hInst, NULL);
        }
        const char* tabNames[3] = { "Income & Outcome", "Suppliers", "Clients & Products" };
        for (int i = 0; i < 3; i++)
            tabBtn[i] = CreateWindowExA(0, "BUTTON", tabNames[i], WS_CHILD | BS_OWNERDRAW,
                                        X0 + i * 178, 74, 170, 34, hwnd, (HMENU)(INT_PTR)(200 + i), hInst, NULL);

        if (!fileExists("suppliers.txt") && !fileExists("products.txt")) seedAll();
        else loadAll();

        buildPartyPage(pages[PG_SUP], suppliers, true);
        buildPartyPage(pages[PG_CLI], clients, false);
        buildProductPage(pages[PG_PRO]);
        buildStockPage(pages[PG_STK]);
        buildSalesPage(pages[PG_SAL]);
        buildFinancePage(pages[PG_FIN]);
        buildSettingsPage(pages[PG_SET]);

        hStatus = mk("STATIC", "", SS_LEFT, X0, CH - 24, CW, 20);
        ShowWindow(hStatus, SW_SHOW);
        showPage(PG_MENU);
        return 0;
    }
    case WM_COMMAND: {
        int id = LOWORD(wp), code = HIWORD(wp);
        HWND ctl = (HWND)lp;
        if (code == BN_CLICKED) {
            if (id >= 100 && id < 100 + N_NAV) navClick(id - 100);
            else if (id >= 200 && id < 203) showPage(PG_FIN + (id - 200));
            else if (id >= 1000 && id < 1000 + (int)actions.size()) actions[id - 1000]();
        } else if (ctl && (code == EN_CHANGE || code == CBN_SELCHANGE)) {
            if (ctl == hCurCombo && code == CBN_SELCHANGE) {
                curIndex = comboSel(hCurCombo);
                cur = CURS[curIndex];
                refreshAll();
                return 0;
            }
            for (int i = 0; i < N_PAGES; i++) {
                Page& pg = pages[i];
                if ((ctl == pg.search || ctl == pg.c1 || ctl == pg.c2) && pg.refresh) pg.refresh();
            }
        }
        return 0;
    }
    case WM_DRAWITEM:
        drawButton((DRAWITEMSTRUCT*)lp);
        return TRUE;
    case WM_LBUTTONDOWN:
        if (curPage == PG_MENU) {
            int i = menuHit((short)LOWORD(lp), (short)HIWORD(lp));
            if (i >= 0) {
                if (MENU_PG[i] < 0) PostMessageA(hwnd, WM_CLOSE, 0, 0);
                else showPage(MENU_PG[i]);
            }
        }
        return 0;
    case WM_SETCURSOR:
        if (LOWORD(lp) == HTCLIENT && curPage == PG_MENU) {
            POINT pt;
            GetCursorPos(&pt);
            ScreenToClient(hwnd, &pt);
            if (menuHit(pt.x, pt.y) >= 0) {
                SetCursor(LoadCursorA(NULL, (LPCSTR)IDC_HAND));
                return TRUE;
            }
        }
        break;
    case WM_PAINT: {
        PAINTSTRUCT ps;
        HDC dc = BeginPaint(hwnd, &ps);
        RECT sb = { 0, 0, SIDE_W, CH };
        FillRect(dc, &sb, brNavy);
        SetBkMode(dc, TRANSPARENT);
        txt(dc, fBrand, RGB(255, 255, 255), 24, 24, "Stock Hub");
        txt(dc, fTitle, COL_TEXT, X0, 20, TITLES[curPage]);
        paintPage(dc);
        EndPaint(hwnd, &ps);
        return 0;
    }
    case WM_CTLCOLORSTATIC:
        SetBkMode((HDC)wp, TRANSPARENT);
        SetTextColor((HDC)wp, COL_MUTED);
        return (LRESULT)brBg;
    case WM_DESTROY:
        saveAll();
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcA(hwnd, msg, wp, lp);
}

int WINAPI WinMain(HINSTANCE hi, HINSTANCE, LPSTR, int nShow) {
    hInst = hi;
    INITCOMMONCONTROLSEX ic;
    ic.dwSize = sizeof(ic);
    ic.dwICC = ICC_LISTVIEW_CLASSES;
    InitCommonControlsEx(&ic);

    fUI    = makeFont(-15, 400);
    fBold  = makeFont(-15, 700);
    fBrand = makeFont(-24, 700);
    fTitle = makeFont(-30, 700);
    fNum   = makeFont(-26, 700);
    fNav   = makeFont(-15, 600);
    brNavy   = CreateSolidBrush(COL_NAVY);
    brNavSel = CreateSolidBrush(COL_NAVSEL);
    brBg     = CreateSolidBrush(COL_BG);
    brCard   = CreateSolidBrush(RGB(255, 255, 255));
    brBlue   = CreateSolidBrush(COL_BLUE);
    brBlueDk = CreateSolidBrush(COL_BLUEDK);
    brGray   = CreateSolidBrush(COL_GRAY);
    brGrayDk = CreateSolidBrush(COL_GRAYDK);
    brRed    = CreateSolidBrush(COL_RED);
    brRedDk  = CreateSolidBrush(COL_REDDK);
    brBarRed = CreateSolidBrush(RGB(185, 28, 28));
    penBorder = CreatePen(PS_SOLID, 1, COL_BORDER);

    WNDCLASSA wc;
    ZeroMemory(&wc, sizeof(wc));
    wc.lpfnWndProc = WndProc;
    wc.hInstance = hi;
    wc.hCursor = LoadCursorA(NULL, (LPCSTR)IDC_ARROW);
    wc.hbrBackground = brBg;
    wc.lpszClassName = "StockHubWnd";
    RegisterClassA(&wc);

    WNDCLASSA dc;
    ZeroMemory(&dc, sizeof(dc));
    dc.lpfnWndProc = DlgProc;
    dc.hInstance = hi;
    dc.hCursor = LoadCursorA(NULL, (LPCSTR)IDC_ARROW);
    dc.hbrBackground = brCard;
    dc.lpszClassName = "StockHubDlg";
    RegisterClassA(&dc);

    DWORD style = WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX | WS_CLIPCHILDREN;
    RECT r = { 0, 0, X0 + CW + 28, CH };
    AdjustWindowRect(&r, style, FALSE);
    HWND w = CreateWindowA("StockHubWnd", "Stock Hub", style,
                           CW_USEDEFAULT, CW_USEDEFAULT, r.right - r.left, r.bottom - r.top,
                           NULL, NULL, hi, NULL);
    ShowWindow(w, nShow);
    UpdateWindow(w);

    MSG m;
    while (GetMessageA(&m, NULL, 0, 0) > 0) {
        TranslateMessage(&m);
        DispatchMessageA(&m);
    }
    return (int)m.wParam;
}

// Lets the program also build as a "console" project in some IDEs.
int main() {
    return WinMain(GetModuleHandleA(NULL), NULL, GetCommandLineA(), SW_SHOWDEFAULT);
}