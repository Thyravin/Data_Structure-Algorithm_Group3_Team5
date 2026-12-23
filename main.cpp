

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

#include "stock.h"  

#ifdef _MSC_VER
#pragma comment(lib, "comctl32.lib")
#pragma comment(lib, "gdi32.lib")
#pragma comment(linker, "\"/manifestdependency:type='win32' name='Microsoft.Windows.Common-Controls' version='6.0.0.0' processorArchitecture='*' publicKeyToken='6595b64144ccf1df' language='*'\"")
#endif

using namespace std;



static const int SIDE_W = 232;
static const int X0 = 262;         
static const int CW = 910;          
static const int CH = 580;         
static int curW = X0 + CW + 28;
static int curH = CH;
static int minWinW = 0, minWinH = 0;

static const COLORREF COL_NAVY   = RGB(20, 33, 61);
static const COLORREF COL_NAVSEL = RGB(58, 70, 100);
static const COLORREF COL_BG     = RGB(242, 245, 249);
static const COLORREF COL_TEXT   = RGB(15, 31, 61);
static const COLORREF COL_MUTED  = RGB(74, 85, 104);
static const COLORREF COL_BLUE   = RGB(22, 93, 240);
static const COLORREF COL_BLUEDK = RGB(18, 76, 198);
static const COLORREF COL_BORDER = RGB(229, 234, 242);
static const COLORREF COL_GRAY   = RGB(229, 232, 238);
static const COLORREF COL_GRAYDK = RGB(212, 216, 224);
static const COLORREF COL_RED    = RGB(249, 218, 218);
static const COLORREF COL_REDDK  = RGB(242, 194, 194);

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
    "Add, Edit, Delete, View, Search Product (with Size), Sell to client, Restock from supplier",
    "Stock in, stock out, stock movement history, low stock",
    "Sale to customer, delivery status: pending, shipped, delivered, cancelled",
    "Income and outcome, supplier statistics, product statistics, active and inactive suppliers",
    "Application and database settings",
    "Close application" };
static const int MENU_PG[8] = { PG_SUP, PG_CLI, PG_PRO, PG_STK, PG_SAL, PG_FIN, PG_SET, -1 };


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
        f << "P001|T-Shirt|M|S001|12.50|500\n";
        f << "P002|Jeans|L|S002|25.00|300\n";
        f << "P003|Hoodie|XL|S003|30.00|180\n";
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

static HFONT makeFont(int height, int weight) {
    return CreateFontA(height, 0, 0, 0, weight, 0, 0, 0, DEFAULT_CHARSET,
                       OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, 5,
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

static HWND pBtnRet(Page& pg, const char* text, int x, int y, int w, int h, int style, function<void()> fn) {
    int id = 1000 + (int)actions.size();
    actions.push_back(fn);
    btnStyle.push_back(style);
    HWND b = mk("BUTTON", text, BS_OWNERDRAW, x, y, w, h, 0, id);
    pg.ctrls.push_back(b);
    return b;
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
//  Reusable Rounded Card Table (Suppliers, Clients, Stock, Sales, Finance)
// =====================================================================

struct CTBtn {
    string label;
    int width;
    bool danger;
};
struct CTRow {
    string id;
    vector<string> cells;
    vector<CTBtn> btns;
};
struct CTCol {
    string title;
    int width;
    bool bold;
    bool colorStatus;
    int align;          // 0 = left, 1 = right
};
static CTCol ctCol(const char* title, int width, bool bold = false, bool colorStatus = false, int align = 0) {
    CTCol c;
    c.title = title; c.width = width; c.bold = bold; c.colorStatus = colorStatus; c.align = align;
    return c;
}
static CTBtn ctBtn(const string& label, int width, bool danger = false) {
    CTBtn b;
    b.label = label; b.width = width; b.danger = danger;
    return b;
}

struct CardTable {
    HWND hwnd = NULL;
    int padX = 18;
    int hdrH = 44;
    int rowH = 52;
    int btnH = 30;
    int btnGap = 7;
    int scroll = 0;
    int hoverRow = -1, hoverBtn = -1;
    int pressRow = -1, pressBtn = -1;
    bool tracking = false;
    string emptyText = "No records found.";
    string actionsTitle = "";
    vector<CTCol> cols;
    vector<CTRow> rows;
    function<void(int row, int btn)> onBtn;
};

static COLORREF statusTextColor(const string& s) {
    if (s == "Active" || s == "OK" || s == "Delivered" || s == "Stock in" || s == "In" || s == "Income")
        return RGB(21, 128, 61);
    if (s == "Low" || s == "Pending")
        return RGB(180, 83, 9);
    if (s == "Shipped")
        return RGB(29, 78, 216);
    if (s == "Inactive" || s == "Out of stock" || s == "Cancelled" || s == "Stock out" || s == "Out" || s == "Outcome")
        return RGB(185, 28, 28);
    return COL_TEXT;
}

static int ctMaxScroll(const CardTable* ct, int cardH) {
    int bodyH = max(1, cardH - ct->hdrH - 6);
    return max(0, (int)ct->rows.size() * ct->rowH - bodyH);
}

static void ctSyncScroll(CardTable* ct) {
    if (!ct || !ct->hwnd) return;
    RECT rc;
    GetClientRect(ct->hwnd, &rc);
    int bodyH = max(1, (int)rc.bottom - ct->hdrH - 6);
    int mx = ctMaxScroll(ct, rc.bottom);
    if (ct->scroll < 0) ct->scroll = 0;
    if (ct->scroll > mx) ct->scroll = mx;

    SCROLLINFO si;
    ZeroMemory(&si, sizeof(si));
    si.cbSize = sizeof(si);
    si.fMask = SIF_RANGE | SIF_PAGE | SIF_POS;
    si.nMin = 0;
    si.nMax = max(0, (int)ct->rows.size() * ct->rowH - 1);
    si.nPage = (UINT)bodyH;
    si.nPos = ct->scroll;
    SetScrollInfo(ct->hwnd, SB_VERT, &si, TRUE);
}

static void ctRefresh(CardTable* ct) {
    if (!ct) return;
    ct->hoverRow = ct->hoverBtn = ct->pressRow = ct->pressBtn = -1;
    ctSyncScroll(ct);
    if (ct->hwnd) InvalidateRect(ct->hwnd, NULL, FALSE);
}

static int ctActionsX(const CardTable* ct) {
    int x = ct->padX;
    for (size_t c = 0; c < ct->cols.size(); c++) x += ct->cols[c].width;
    return x;
}

static RECT ctBtnRect(const CardTable* ct, int rowIdx, int btnIdx) {
    int yTop = ct->hdrH + rowIdx * ct->rowH - ct->scroll;
    int btnY = yTop + (ct->rowH - ct->btnH) / 2;
    int x = ctActionsX(ct);
    const CTRow& row = ct->rows[rowIdx];
    for (int i = 0; i < btnIdx; i++) x += row.btns[i].width + ct->btnGap;
    RECT r = { x, btnY, x + row.btns[btnIdx].width, btnY + ct->btnH };
    return r;
}

static bool ctHitTest(const CardTable* ct, int mx, int my, int h, int& outRow, int& outBtn) {
    outRow = -1;
    outBtn = -1;
    if (my < ct->hdrH || my >= h - 4) return false;
    for (size_t i = 0; i < ct->rows.size(); i++) {
        int yTop = ct->hdrH + (int)i * ct->rowH - ct->scroll;
        if (my < yTop || my >= yTop + ct->rowH) continue;
        for (size_t b = 0; b < ct->rows[i].btns.size(); b++) {
            RECT r = ctBtnRect(ct, (int)i, (int)b);
            if (mx >= r.left && mx < r.right && my >= r.top && my < r.bottom) {
                outRow = (int)i;
                outBtn = (int)b;
                return true;
            }
        }
        return false;
    }
    return false;
}

static LRESULT CALLBACK CardTableProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    CardTable* ct = (CardTable*)GetWindowLongPtrA(hwnd, GWLP_USERDATA);
    switch (msg) {
    case WM_CREATE: {
        CREATESTRUCTA* cs = (CREATESTRUCTA*)lp;
        SetWindowLongPtrA(hwnd, GWLP_USERDATA, (LONG_PTR)cs->lpCreateParams);
        return 0;
    }
    case WM_ERASEBKGND:
        return 1;
    case WM_SIZE:
        if (ct) ctSyncScroll(ct);
        InvalidateRect(hwnd, NULL, FALSE);
        return 0;
    case WM_VSCROLL: {
        if (!ct) return 0;
        RECT rc;
        GetClientRect(hwnd, &rc);
        int code = LOWORD(wp);
        int mx = ctMaxScroll(ct, rc.bottom);
        int page = max(ct->rowH, (int)rc.bottom - ct->hdrH - ct->rowH);
        if (code == SB_LINEUP) ct->scroll -= 30;
        else if (code == SB_LINEDOWN) ct->scroll += 30;
        else if (code == SB_PAGEUP) ct->scroll -= page;
        else if (code == SB_PAGEDOWN) ct->scroll += page;
        else if (code == SB_THUMBTRACK || code == SB_THUMBPOSITION) {
            SCROLLINFO si = { sizeof(si), SIF_TRACKPOS };
            GetScrollInfo(hwnd, SB_VERT, &si);
            ct->scroll = si.nTrackPos;
        }
        if (ct->scroll < 0) ct->scroll = 0;
        if (ct->scroll > mx) ct->scroll = mx;
        ctSyncScroll(ct);
        InvalidateRect(hwnd, NULL, FALSE);
        return 0;
    }
    case WM_MOUSEWHEEL: {
        if (!ct) return 0;
        RECT rc;
        GetClientRect(hwnd, &rc);
        int delta = GET_WHEEL_DELTA_WPARAM(wp);
        ct->scroll -= (delta / 120) * 40;
        int mx = ctMaxScroll(ct, rc.bottom);
        if (ct->scroll < 0) ct->scroll = 0;
        if (ct->scroll > mx) ct->scroll = mx;
        ctSyncScroll(ct);
        InvalidateRect(hwnd, NULL, FALSE);
        return 0;
    }
    case WM_MOUSEMOVE: {
        if (!ct) return 0;
        if (!ct->tracking) {
            TRACKMOUSEEVENT tme = { sizeof(tme), TME_LEAVE, hwnd, 0 };
            TrackMouseEvent(&tme);
            ct->tracking = true;
        }
        RECT rc;
        GetClientRect(hwnd, &rc);
        int r = -1, b = -1;
        ctHitTest(ct, (short)LOWORD(lp), (short)HIWORD(lp), rc.bottom, r, b);
        if (r != ct->hoverRow || b != ct->hoverBtn) {
            ct->hoverRow = r;
            ct->hoverBtn = b;
            InvalidateRect(hwnd, NULL, FALSE);
        }
        return 0;
    }
    case WM_MOUSELEAVE:
        if (!ct) return 0;
        ct->tracking = false;
        if (ct->hoverRow != -1 || ct->hoverBtn != -1) {
            ct->hoverRow = ct->hoverBtn = -1;
            InvalidateRect(hwnd, NULL, FALSE);
        }
        return 0;
    case WM_SETCURSOR:
        if (ct && LOWORD(lp) == HTCLIENT && ct->hoverBtn >= 0) {
            SetCursor(LoadCursorA(NULL, (LPCSTR)IDC_HAND));
            return TRUE;
        }
        break;
    case WM_LBUTTONDOWN: {
        if (!ct) return 0;
        RECT rc;
        GetClientRect(hwnd, &rc);
        int r = -1, b = -1;
        if (ctHitTest(ct, (short)LOWORD(lp), (short)HIWORD(lp), rc.bottom, r, b)) {
            ct->pressRow = r;
            ct->pressBtn = b;
            SetCapture(hwnd);
            InvalidateRect(hwnd, NULL, FALSE);
        }
        return 0;
    }
    case WM_LBUTTONUP: {
        if (!ct) return 0;
        int pr = ct->pressRow, pb = ct->pressBtn;
        if (pr >= 0) {
            ReleaseCapture();
            ct->pressRow = ct->pressBtn = -1;
            RECT rc;
            GetClientRect(hwnd, &rc);
            int r = -1, b = -1;
            ctHitTest(ct, (short)LOWORD(lp), (short)HIWORD(lp), rc.bottom, r, b);
            InvalidateRect(hwnd, NULL, FALSE);
            if (r == pr && b == pb && ct->onBtn) ct->onBtn(r, b);
        }
        return 0;
    }
    case WM_PAINT: {
        PAINTSTRUCT ps;
        HDC hdc = BeginPaint(hwnd, &ps);
        RECT rc;
        GetClientRect(hwnd, &rc);
        int w = rc.right, h = rc.bottom;
        if (w <= 0 || h <= 0) { EndPaint(hwnd, &ps); return 0; }

        HDC dc = CreateCompatibleDC(hdc);
        HBITMAP bmp = CreateCompatibleBitmap(hdc, w, h);
        HBITMAP oldBmp = (HBITMAP)SelectObject(dc, bmp);

        FillRect(dc, &rc, brBg);
        SetBkMode(dc, TRANSPARENT);

        HBRUSH oldBr = (HBRUSH)SelectObject(dc, brCard);
        HPEN oldPen = (HPEN)SelectObject(dc, penBorder);
        RoundRect(dc, 0, 0, w, h, 14, 14);

        HFONT oldF = (HFONT)SelectObject(dc, fNav);
        if (ct) {
            SetTextColor(dc, COL_MUTED);
            int x = ct->padX;
            for (size_t c = 0; c < ct->cols.size(); c++) {
                RECT hr = { x, 6, x + ct->cols[c].width - 8, ct->hdrH - 2 };
                UINT fmt = DT_SINGLELINE | DT_VCENTER | DT_NOPREFIX | (ct->cols[c].align == 1 ? DT_RIGHT : DT_LEFT);
                DrawTextA(dc, ct->cols[c].title.c_str(), -1, &hr, fmt);
                x += ct->cols[c].width;
            }
            if (!ct->actionsTitle.empty()) {
                RECT hr = { x, 6, w - ct->padX, ct->hdrH - 2 };
                DrawTextA(dc, ct->actionsTitle.c_str(), -1, &hr, DT_SINGLELINE | DT_VCENTER | DT_LEFT | DT_NOPREFIX);
            }

            MoveToEx(dc, ct->padX, ct->hdrH - 1, NULL);
            LineTo(dc, w - ct->padX, ct->hdrH - 1);

            int saved = SaveDC(dc);
            IntersectClipRect(dc, 2, ct->hdrH, w - 2, h - 4);

            if (ct->rows.empty()) {
                SelectObject(dc, fUI);
                SetTextColor(dc, COL_MUTED);
                RECT er = { ct->padX, ct->hdrH, w - ct->padX, h - 10 };
                DrawTextA(dc, ct->emptyText.c_str(), -1, &er, DT_SINGLELINE | DT_VCENTER | DT_CENTER | DT_NOPREFIX);
            } else {
                for (size_t i = 0; i < ct->rows.size(); i++) {
                    int y0 = ct->hdrH + (int)i * ct->rowH - ct->scroll;
                    if (y0 + ct->rowH < ct->hdrH || y0 >= h) continue;

                    if (i > 0) {
                        SelectObject(dc, penBorder);
                        MoveToEx(dc, ct->padX, y0, NULL);
                        LineTo(dc, w - ct->padX, y0);
                    }

                    const CTRow& row = ct->rows[i];
                    int cx = ct->padX;
                    for (size_t c = 0; c < ct->cols.size() && c < row.cells.size(); c++) {
                        SelectObject(dc, (ct->cols[c].bold || ct->cols[c].colorStatus) ? fBold : fUI);
                        SetTextColor(dc, ct->cols[c].colorStatus ? statusTextColor(row.cells[c]) : COL_TEXT);
                        RECT cr = { cx, y0, cx + ct->cols[c].width - 8, y0 + ct->rowH };
                        UINT fmt = DT_SINGLELINE | DT_VCENTER | DT_END_ELLIPSIS | DT_NOPREFIX |
                                   (ct->cols[c].align == 1 ? DT_RIGHT : DT_LEFT);
                        DrawTextA(dc, row.cells[c].c_str(), -1, &cr, fmt);
                        cx += ct->cols[c].width;
                    }

                    for (size_t b = 0; b < row.btns.size(); b++) {
                        RECT br = ctBtnRect(ct, (int)i, (int)b);
                        bool active = ((int)i == ct->pressRow && (int)b == ct->pressBtn) ||
                                      ((int)i == ct->hoverRow && (int)b == ct->hoverBtn);
                        HBRUSH bBrush = row.btns[b].danger ? (active ? brRedDk : brRed) : (active ? brGrayDk : brGray);
                        COLORREF tCol = row.btns[b].danger ? RGB(153, 27, 27) : RGB(30, 41, 59);
                        SelectObject(dc, bBrush);
                        SelectObject(dc, GetStockObject(NULL_PEN));
                        RoundRect(dc, br.left, br.top, br.right, br.bottom, 10, 10);
                        SelectObject(dc, fNav);
                        SetTextColor(dc, tCol);
                        DrawTextA(dc, row.btns[b].label.c_str(), -1, &br, DT_SINGLELINE | DT_VCENTER | DT_CENTER | DT_NOPREFIX);
                    }
                }
            }
            RestoreDC(dc, saved);
        }

        SelectObject(dc, oldF);
        SelectObject(dc, oldPen);
        SelectObject(dc, oldBr);

        BitBlt(hdc, 0, 0, w, h, dc, 0, 0, SRCCOPY);
        SelectObject(dc, oldBmp);
        DeleteObject(bmp);
        DeleteDC(dc);
        EndPaint(hwnd, &ps);
        return 0;
    }
    }
    return DefWindowProcA(hwnd, msg, wp, lp);
}

static HWND createCardTable(Page& pg, CardTable& ct, int x, int y, int w, int h) {
    ct.hwnd = CreateWindowExA(0, "StockHubCardTable", "", WS_CHILD | WS_VSCROLL,
                              x, y, w, h, hMain, NULL, hInst, &ct);
    pg.ctrls.push_back(ct.hwnd);
    return ct.hwnd;
}

static WNDPROC origHintEditProc = NULL;
static LRESULT CALLBACK HintEditProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    LRESULT res = CallWindowProcA(origHintEditProc, hwnd, msg, wp, lp);
    if (msg == WM_PAINT && GetWindowTextLengthA(hwnd) == 0) {
        const char* hint = (const char*)GetPropA(hwnd, "SH_HINT");
        if (hint && hint[0]) {
            HDC dc = GetDC(hwnd);
            RECT r;
            GetClientRect(hwnd, &r);
            SetBkMode(dc, TRANSPARENT);
            HFONT oldF = (HFONT)SelectObject(dc, fUI);
            SetTextColor(dc, COL_MUTED);
            DrawTextA(dc, hint, -1, &r, DT_SINGLELINE | DT_VCENTER | DT_LEFT | DT_NOPREFIX);
            SelectObject(dc, oldF);
            ReleaseDC(hwnd, dc);
        }
    }
    return res;
}

static HWND createRoundedSearch(Page& pg, int x, int y, int w, int h, const char* hint) {
    HWND e = mk("EDIT", "", ES_AUTOHSCROLL, x + 12, y + (h - 20) / 2, w - 24, 20);
    SetPropA(e, "SH_HINT", (HANDLE)hint);
    WNDPROC prev = (WNDPROC)SetWindowLongPtrA(e, GWLP_WNDPROC, (LONG_PTR)HintEditProc);
    if (!origHintEditProc) origHintEditProc = prev;
    pg.ctrls.push_back(e);
    return e;
}

static CardTable ctSup, ctCli, ctStockProd, ctStockMove, ctSales, ctFinance;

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
    CardTable* ct = sup ? &ctSup : &ctCli;
    string what = sup ? "Supplier" : "Client";

    pg.search = createRoundedSearch(pg, X0, 74, sup ? 230 : 280, 36,
                                    sup ? "Search supplier or city" : "Search client or city");
    if (sup) {
        pg.c1 = pCombo(pg, X0 + 240, 78, 140, "All status|Active|Inactive");
        pg.c2 = pCombo(pg, X0 + 390, 78, 150, "Sort: Name|Sort: City|Sort: Newest");
    }

    ct->padX = 18;
    ct->hdrH = 44;
    ct->rowH = 54;
    ct->btnH = 32;
    ct->btnGap = 8;
    ct->emptyText = sup ? "No suppliers found." : "No clients found.";
    ct->actionsTitle = "Actions";
    ct->cols.clear();
    ct->cols.push_back(ctCol("ID", 60));
    ct->cols.push_back(ctCol("Name", 242, true));
    ct->cols.push_back(ctCol("City", 158));
    ct->cols.push_back(ctCol("Status", 86, false, true));
    createCardTable(pg, *ct, X0, 122, CW, 424);

    ct->onBtn = [ct, d, sup, what](int row, int btn) {
        if (row < 0 || row >= (int)ct->rows.size()) return;
        string id = ct->rows[row].id;
        Party* s = findParty(*d, id);
        if (!s) return;
        if (btn == 0) {
            string t = "ID: " + s->id + "\nName: " + s->name + "\nEmail: " + (s->email.empty() ? "-" : s->email) +
                       "\nPhone: " + (s->phone.empty() ? "-" : s->phone) + "\nCity: " + (s->city.empty() ? "-" : s->city) +
                       "\nStatus: " + (s->active ? "Active" : "Inactive") + "\n\n";
            if (sup) {
                int n = 0;
                string list;
                for (Product* pr = pm.getHead(); pr; pr = pr->next)
                    if (pr->supplierId == id) { n++; list += "  - " + pr->name + " [" + pr->size + "]  (" + fmtMoney(pr->price) + ")\n"; }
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
        } else if (btn == 1) {
            Party np = *s;
            if (!partyForm(sup ? "Update supplier" : "Update client", np)) return;
            *s = np;
            refreshAll();
            setStatus(what + " updated.");
        } else if (btn == 2) {
            s->active = !s->active;
            refreshAll();
            setStatus(what + " " + s->id + " is now " + (s->active ? "Active." : "Inactive."));
        } else if (btn == 3) {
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
        }
    };

    pg.refresh = [p, d, ct]() {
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
        ct->rows.clear();
        for (size_t i = 0; i < a.size(); i++) {
            CTRow row;
            row.id = a[i].id;
            row.cells.push_back(a[i].id);
            row.cells.push_back(a[i].name);
            row.cells.push_back(a[i].city);
            row.cells.push_back(a[i].active ? "Active" : "Inactive");
            row.btns.push_back(ctBtn("Details", 66));
            row.btns.push_back(ctBtn("Edit", 52));
            row.btns.push_back(ctBtn(a[i].active ? "Deactivate" : "Activate", 90));
            row.btns.push_back(ctBtn("Delete", 64, true));
            ct->rows.push_back(row);
        }
        ctRefresh(ct);
    };

    string addText = "+ Add " + what;
    pBtnRet(pg, addText.c_str(), X0 + CW - 160, 74, 160, 36, 0, [d, sup, what]() {
        Party np;
        if (!partyForm(sup ? "Add supplier" : "Add client", np)) return;
        np.id = nextId(sup ? 'S' : 'C', *d);
        np.active = true;
        d->push_back(np);
        refreshAll();
        setStatus(what + " added.");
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
static vector<string> sizeItems() {
    static const char* SIZES[7] = { "XS", "S", "M", "L", "XL", "XXL", "Free Size" };
    vector<string> it;
    for (int i = 0; i < 7; i++) it.push_back(SIZES[i]);
    return it;
}
static vector<string> productItems(bool onlyInStock) {
    vector<string> it;
    for (Product* p = pm.getHead(); p; p = p->next)
        if (!onlyInStock || p->quantity > 0)
            it.push_back(p->id + " - " + p->name + " [" + p->size + "] (stock " + to_string(p->quantity) + ")");
    return it;
}

static void addProductAction() {
    if (suppliers.empty()) { warnBox("Add a supplier first."); return; }
    vector<FField> f;
    f.push_back(ff("Product name", 0));
    f.push_back(ff("Size", 1, "M", sizeItems()));
    f.push_back(ff("Supplier", 1, "", supplierItems(false)));
    f.push_back(ff("Price", 0));
    f.push_back(ff("Quantity (opening stock)", 0, "0"));
    string newId;
    bool ok = runForm("Add product", f, "Add product", [&newId](vector<FField>& v) -> string {
        double price;
        int qty;
        if (!parsePrice(v[3].value, price)) return "Price must be a number (0 or more).";
        if (!parseQty(v[4].value, qty, true)) return "Quantity must be a whole number (0 or more).";
        string err;
        newId = pm.addProduct(v[0].value, v[1].value, idOf(v[2].value), price, err);
        if (newId.empty()) return err;
        if (qty > 0) sm.stockIn(newId, qty, "Adjustment", err);
        return "";
    });
    if (ok) { refreshAll(); setStatus("Product added. ID = " + newId); }
}

static void editProductAction(const string& pid) {
    Product* p = pm.findProduct(pid);
    if (!p) { warnBox("Product not found."); return; }
    if (suppliers.empty()) { warnBox("Add a supplier first."); return; }
    vector<FField> f;
    f.push_back(ff("Product name", 0, p->name));
    f.push_back(ff("Size", 1, p->size, sizeItems()));
    f.push_back(ff("Supplier", 1, p->supplierId + " - " + supName(p->supplierId), supplierItems(false)));
    f.push_back(ff("Price", 0, num2(p->price)));
    bool ok = runForm("Edit product " + p->id, f, "Save", [pid](vector<FField>& v) -> string {
        double price;
        if (!parsePrice(v[3].value, price)) return "Price must be a number (0 or more).";
        string err;
        if (!pm.updateProduct(pid, v[0].value, v[1].value, idOf(v[2].value), price, err)) return err;
        return "";
    });
    if (ok) { refreshAll(); setStatus("Product updated. ID = " + pid); }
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

struct ProdRow {
    string id, name, size, supplier, price, qty;
};

static const int PROD_SEARCH_Y = 74;
static const int PROD_SEARCH_W = 248;
static const int PROD_SEARCH_H = 38;
static const int PROD_CARD_Y   = 126;
static const int PROD_HDR_H    = 48;
static const int PROD_ROW_H    = 60;

static HWND hProdCard = NULL;
static HWND hProdAddBtn = NULL;
static WNDPROC origSearchProc = NULL;
static vector<ProdRow> prodRows;
static int prodScroll = 0;
static int prodHoverRow = -1, prodHoverBtn = -1;
static int prodPressRow = -1, prodPressBtn = -1;
static bool prodTracking = false;

static void prodCardLayout(int w, int colX[7], int colW[7], int btnW[4], int& btnGap) {
    int padX = 16;
    int extra = max(0, w - CW);
    int wId = 52;
    int wProd = 142 + extra / 2;
    int wSize = 76;
    int wSup = 140 + (extra - extra / 2);
    int wPrice = 68;
    int wQty = 48;
    int wAct = max(322, w - 2 * padX - (wId + wProd + wSize + wSup + wPrice + wQty));

    colX[0] = padX;                colW[0] = wId;
    colX[1] = colX[0] + wId;       colW[1] = wProd;
    colX[2] = colX[1] + wProd;     colW[2] = wSize;
    colX[3] = colX[2] + wSize;     colW[3] = wSup;
    colX[4] = colX[3] + wSup;      colW[4] = wPrice;
    colX[5] = colX[4] + wPrice;    colW[5] = wQty;
    colX[6] = colX[5] + wQty;      colW[6] = wAct;

    btnW[0] = 104;
    btnW[1] = 72;
    btnW[2] = 56;
    btnW[3] = 66;
    btnGap = 8;
}

static RECT prodCardBtnRect(int rowIdx, int btnIdx, int w) {
    int colX[7], colW[7], btnW[4], btnGap = 8;
    prodCardLayout(w, colX, colW, btnW, btnGap);
    int yTop = PROD_HDR_H + rowIdx * PROD_ROW_H - prodScroll;
    int btnY = yTop + (PROD_ROW_H - 34) / 2;
    int x = colX[6];
    for (int i = 0; i < btnIdx; i++) x += btnW[i] + btnGap;
    RECT r = { x, btnY, x + btnW[btnIdx], btnY + 34 };
    return r;
}

static int prodMaxScroll(int cardH) {
    int bodyH = max(1, cardH - PROD_HDR_H - 6);
    return max(0, (int)prodRows.size() * PROD_ROW_H - bodyH);
}

static void syncProdScroll() {
    if (!hProdCard) return;
    RECT rc;
    GetClientRect(hProdCard, &rc);
    int bodyH = max(1, (int)rc.bottom - PROD_HDR_H - 6);
    int mx = prodMaxScroll(rc.bottom);
    if (prodScroll < 0) prodScroll = 0;
    if (prodScroll > mx) prodScroll = mx;

    SCROLLINFO si;
    ZeroMemory(&si, sizeof(si));
    si.cbSize = sizeof(si);
    si.fMask = SIF_RANGE | SIF_PAGE | SIF_POS;
    si.nMin = 0;
    si.nMax = max(0, (int)prodRows.size() * PROD_ROW_H - 1);
    si.nPage = (UINT)bodyH;
    si.nPos = prodScroll;
    SetScrollInfo(hProdCard, SB_VERT, &si, TRUE);
}

static bool prodCardHitTest(int mx, int my, int w, int h, int& outRow, int& outBtn) {
    outRow = -1;
    outBtn = -1;
    if (my < PROD_HDR_H || my >= h - 4) return false;
    for (size_t i = 0; i < prodRows.size(); i++) {
        int yTop = PROD_HDR_H + (int)i * PROD_ROW_H - prodScroll;
        if (my < yTop || my >= yTop + PROD_ROW_H) continue;
        for (int b = 0; b < 4; b++) {
            RECT r = prodCardBtnRect((int)i, b, w);
            if (mx >= r.left && mx < r.right && my >= r.top && my < r.bottom) {
                outRow = (int)i;
                outBtn = b;
                return true;
            }
        }
        return false;
    }
    return false;
}

static void triggerProdBtn(int row, int btn) {
    if (row < 0 || row >= (int)prodRows.size()) return;
    string pid = prodRows[row].id;
    if (btn == 0) {
        if (saleForm(pid)) { refreshAll(); setStatus("Sale recorded (delivery: pending)."); }
    } else if (btn == 1) {
        restockAction(pid);
    } else if (btn == 2) {
        editProductAction(pid);
    } else if (btn == 3) {
        if (!pm.findProduct(pid)) return;
        if (!confirmBox("Delete this product?")) return;
        string err;
        if (pm.deleteProduct(pid, err)) { refreshAll(); setStatus("Product deleted."); }
        else warnBox(err);
    }
}

static LRESULT CALLBACK SearchEditProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    LRESULT res = CallWindowProcA(origSearchProc, hwnd, msg, wp, lp);
    if (msg == WM_PAINT && GetWindowTextLengthA(hwnd) == 0) {
        HDC dc = GetDC(hwnd);
        RECT r;
        GetClientRect(hwnd, &r);
        SetBkMode(dc, TRANSPARENT);
        HFONT oldF = (HFONT)SelectObject(dc, fUI);
        SetTextColor(dc, COL_MUTED);
        DrawTextA(dc, "Search product, size or supplier", -1, &r, DT_SINGLELINE | DT_VCENTER | DT_LEFT | DT_NOPREFIX);
        SelectObject(dc, oldF);
        ReleaseDC(hwnd, dc);
    }
    return res;
}

static LRESULT CALLBACK ProdCardProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
    case WM_ERASEBKGND:
        return 1;
    case WM_SIZE:
        syncProdScroll();
        InvalidateRect(hwnd, NULL, FALSE);
        return 0;
    case WM_VSCROLL: {
        RECT rc;
        GetClientRect(hwnd, &rc);
        int code = LOWORD(wp);
        int mx = prodMaxScroll(rc.bottom);
        int page = max(PROD_ROW_H, (int)rc.bottom - PROD_HDR_H - PROD_ROW_H);
        if (code == SB_LINEUP) prodScroll -= 30;
        else if (code == SB_LINEDOWN) prodScroll += 30;
        else if (code == SB_PAGEUP) prodScroll -= page;
        else if (code == SB_PAGEDOWN) prodScroll += page;
        else if (code == SB_THUMBTRACK || code == SB_THUMBPOSITION) {
            SCROLLINFO si = { sizeof(si), SIF_TRACKPOS };
            GetScrollInfo(hwnd, SB_VERT, &si);
            prodScroll = si.nTrackPos;
        }
        if (prodScroll < 0) prodScroll = 0;
        if (prodScroll > mx) prodScroll = mx;
        syncProdScroll();
        InvalidateRect(hwnd, NULL, FALSE);
        return 0;
    }
    case WM_MOUSEWHEEL: {
        RECT rc;
        GetClientRect(hwnd, &rc);
        int delta = GET_WHEEL_DELTA_WPARAM(wp);
        prodScroll -= (delta / 120) * 40;
        int mx = prodMaxScroll(rc.bottom);
        if (prodScroll < 0) prodScroll = 0;
        if (prodScroll > mx) prodScroll = mx;
        syncProdScroll();
        InvalidateRect(hwnd, NULL, FALSE);
        return 0;
    }
    case WM_MOUSEMOVE: {
        if (!prodTracking) {
            TRACKMOUSEEVENT tme = { sizeof(tme), TME_LEAVE, hwnd, 0 };
            TrackMouseEvent(&tme);
            prodTracking = true;
        }
        RECT rc;
        GetClientRect(hwnd, &rc);
        int r = -1, b = -1;
        prodCardHitTest((short)LOWORD(lp), (short)HIWORD(lp), rc.right, rc.bottom, r, b);
        if (r != prodHoverRow || b != prodHoverBtn) {
            prodHoverRow = r;
            prodHoverBtn = b;
            InvalidateRect(hwnd, NULL, FALSE);
        }
        return 0;
    }
    case WM_MOUSELEAVE:
        prodTracking = false;
        if (prodHoverRow != -1 || prodHoverBtn != -1) {
            prodHoverRow = -1;
            prodHoverBtn = -1;
            InvalidateRect(hwnd, NULL, FALSE);
        }
        return 0;
    case WM_SETCURSOR:
        if (LOWORD(lp) == HTCLIENT && prodHoverBtn >= 0) {
            SetCursor(LoadCursorA(NULL, (LPCSTR)IDC_HAND));
            return TRUE;
        }
        break;
    case WM_LBUTTONDOWN: {
        RECT rc;
        GetClientRect(hwnd, &rc);
        int r = -1, b = -1;
        if (prodCardHitTest((short)LOWORD(lp), (short)HIWORD(lp), rc.right, rc.bottom, r, b)) {
            prodPressRow = r;
            prodPressBtn = b;
            SetCapture(hwnd);
            InvalidateRect(hwnd, NULL, FALSE);
        }
        return 0;
    }
    case WM_LBUTTONUP: {
        int pr = prodPressRow, pb = prodPressBtn;
        if (pr >= 0) {
            ReleaseCapture();
            prodPressRow = -1;
            prodPressBtn = -1;
            RECT rc;
            GetClientRect(hwnd, &rc);
            int r = -1, b = -1;
            prodCardHitTest((short)LOWORD(lp), (short)HIWORD(lp), rc.right, rc.bottom, r, b);
            InvalidateRect(hwnd, NULL, FALSE);
            if (r == pr && b == pb) triggerProdBtn(r, b);
        }
        return 0;
    }
    case WM_PAINT: {
        PAINTSTRUCT ps;
        HDC hdc = BeginPaint(hwnd, &ps);
        RECT rc;
        GetClientRect(hwnd, &rc);
        int w = rc.right, h = rc.bottom;

        HDC dc = CreateCompatibleDC(hdc);
        HBITMAP bmp = CreateCompatibleBitmap(hdc, w, h);
        HBITMAP oldBmp = (HBITMAP)SelectObject(dc, bmp);

        FillRect(dc, &rc, brBg);
        SetBkMode(dc, TRANSPARENT);

        HBRUSH oldBr = (HBRUSH)SelectObject(dc, brCard);
        HPEN oldPen = (HPEN)SelectObject(dc, penBorder);
        RoundRect(dc, 0, 0, w, h, 14, 14);

        int colX[7], colW[7], btnW[4], btnGap = 8;
        prodCardLayout(w, colX, colW, btnW, btnGap);

        static const char* HDRS[7] = { "ID", "Product", "Size", "Supplier", "Price", "Qty", "Actions" };
        HFONT oldF = (HFONT)SelectObject(dc, fNav);
        SetTextColor(dc, COL_MUTED);
        for (int c = 0; c < 7; c++) {
            RECT hr = { colX[c], 12, colX[c] + colW[c] - 8, PROD_HDR_H - 4 };
            DrawTextA(dc, HDRS[c], -1, &hr, DT_SINGLELINE | DT_VCENTER | DT_LEFT | DT_NOPREFIX);
        }

        MoveToEx(dc, 16, PROD_HDR_H - 1, NULL);
        LineTo(dc, w - 16, PROD_HDR_H - 1);

        int saved = SaveDC(dc);
        IntersectClipRect(dc, 2, PROD_HDR_H, w - 2, h - 4);

        if (prodRows.empty()) {
            SelectObject(dc, fUI);
            SetTextColor(dc, COL_MUTED);
            RECT er = { 24, PROD_HDR_H, w - 24, h - 12 };
            const char* msgText = (pm.getHead() == NULL) ? "No products yet." : "No products found.";
            DrawTextA(dc, msgText, -1, &er, DT_SINGLELINE | DT_VCENTER | DT_CENTER | DT_NOPREFIX);
        } else {
            static const char* BTNS[4] = { "Sell to client", "Restock", "Edit", "Delete" };
            for (size_t i = 0; i < prodRows.size(); i++) {
                int y0 = PROD_HDR_H + (int)i * PROD_ROW_H - prodScroll;
                if (y0 + PROD_ROW_H < PROD_HDR_H || y0 >= h) continue;

                if (i > 0) {
                    SelectObject(dc, penBorder);
                    MoveToEx(dc, 16, y0, NULL);
                    LineTo(dc, w - 16, y0);
                }

                const ProdRow& row = prodRows[i];
                const string* vals[6] = { &row.id, &row.name, &row.size, &row.supplier, &row.price, &row.qty };
                for (int c = 0; c < 6; c++) {
                    SelectObject(dc, c == 1 ? fBold : fUI);
                    SetTextColor(dc, COL_TEXT);
                    RECT cr = { colX[c], y0, colX[c] + colW[c] - 8, y0 + PROD_ROW_H };
                    DrawTextA(dc, vals[c]->c_str(), -1, &cr, DT_SINGLELINE | DT_VCENTER | DT_END_ELLIPSIS | DT_NOPREFIX);
                }

                for (int b = 0; b < 4; b++) {
                    RECT br = prodCardBtnRect((int)i, b, w);
                    bool active = ((int)i == prodPressRow && b == prodPressBtn) ||
                                  ((int)i == prodHoverRow && b == prodHoverBtn);
                    HBRUSH bBrush = (b < 3) ? (active ? brGrayDk : brGray) : (active ? brRedDk : brRed);
                    COLORREF tCol = (b < 3) ? RGB(30, 41, 59) : RGB(153, 27, 27);
                    SelectObject(dc, bBrush);
                    SelectObject(dc, GetStockObject(NULL_PEN));
                    RoundRect(dc, br.left, br.top, br.right, br.bottom, 10, 10);
                    SelectObject(dc, fNav);
                    SetTextColor(dc, tCol);
                    DrawTextA(dc, BTNS[b], -1, &br, DT_SINGLELINE | DT_VCENTER | DT_CENTER | DT_NOPREFIX);
                }
            }
        }

        RestoreDC(dc, saved);
        SelectObject(dc, oldF);
        SelectObject(dc, oldPen);
        SelectObject(dc, oldBr);

        BitBlt(hdc, 0, 0, w, h, dc, 0, 0, SRCCOPY);
        SelectObject(dc, oldBmp);
        DeleteObject(bmp);
        DeleteDC(dc);
        EndPaint(hwnd, &ps);
        return 0;
    }
    }
    return DefWindowProcA(hwnd, msg, wp, lp);
}

static void buildProductPage(Page& pg) {
    Page* p = &pg;
    pg.search = mk("EDIT", "", ES_AUTOHSCROLL, X0 + 12, PROD_SEARCH_Y + 9, PROD_SEARCH_W - 24, 20);
    origSearchProc = (WNDPROC)SetWindowLongPtrA(pg.search, GWLP_WNDPROC, (LONG_PTR)SearchEditProc);
    pg.ctrls.push_back(pg.search);

    hProdAddBtn = pBtnRet(pg, "+ Add Product", X0 + CW - 144, PROD_SEARCH_Y, 144, PROD_SEARCH_H, 0,
                          []() { addProductAction(); });

    hProdCard = CreateWindowExA(0, "StockHubProdCard", "", WS_CHILD | WS_VSCROLL,
                                X0, PROD_CARD_Y, CW, CH - PROD_CARD_Y - 36,
                                hMain, NULL, hInst, NULL);
    pg.ctrls.push_back(hProdCard);

    pg.refresh = [p]() {
        string k = toLower(getText(p->search));
        prodRows.clear();
        for (Product* pr = pm.getHead(); pr; pr = pr->next) {
            string sn = supName(pr->supplierId);
            if (!k.empty() &&
                toLower(pr->id).find(k) == string::npos &&
                toLower(pr->name).find(k) == string::npos &&
                toLower(pr->size).find(k) == string::npos &&
                toLower(sn).find(k) == string::npos)
                continue;
            ProdRow row;
            row.id = pr->id;
            row.name = pr->name;
            row.size = pr->size;
            row.supplier = sn;
            row.price = fmtMoney(pr->price);
            row.qty = to_string(pr->quantity);
            prodRows.push_back(row);
        }
        prodHoverRow = prodHoverBtn = prodPressRow = prodPressBtn = -1;
        syncProdScroll();
        if (hProdCard) InvalidateRect(hProdCard, NULL, FALSE);
    };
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
    ctStockProd.padX = 12;
    ctStockProd.hdrH = 40;
    ctStockProd.rowH = 44;
    ctStockProd.emptyText = "No products yet.";
    ctStockProd.cols.clear();
    ctStockProd.cols.push_back(ctCol("Product", 112, true));
    ctStockProd.cols.push_back(ctCol("Supplier", 122));
    ctStockProd.cols.push_back(ctCol("Qty", 42));
    ctStockProd.cols.push_back(ctCol("Status", 102, false, true));
    createCardTable(pg, ctStockProd, X0, 244, 420, 302);

    ctStockMove.padX = 12;
    ctStockMove.hdrH = 40;
    ctStockMove.rowH = 44;
    ctStockMove.emptyText = "No movements yet.";
    ctStockMove.cols.clear();
    ctStockMove.cols.push_back(ctCol("Date", 128));
    ctStockMove.cols.push_back(ctCol("Product", 108, true));
    ctStockMove.cols.push_back(ctCol("Type", 46, false, true));
    ctStockMove.cols.push_back(ctCol("Qty", 40));
    ctStockMove.cols.push_back(ctCol("Reason", 113));
    createCardTable(pg, ctStockMove, X0 + 434, 244, 476, 302);

    pg.refresh = []() {
        ctStockProd.rows.clear();
        for (Product* pr = pm.getHead(); pr; pr = pr->next) {
            CTRow row;
            row.id = pr->id;
            row.cells.push_back(pr->name);
            row.cells.push_back(supName(pr->supplierId));
            row.cells.push_back(to_string(pr->quantity));
            row.cells.push_back(pr->quantity < 1 ? "Out of stock" : pr->quantity < 100 ? "Low" : "OK");
            ctStockProd.rows.push_back(row);
        }
        ctRefresh(&ctStockProd);

        ctStockMove.rows.clear();
        for (Movement* m = sm.getTail(); m; m = m->prev) {          // newest first
            CTRow row;
            row.id = m->id;
            row.cells.push_back(m->date);
            row.cells.push_back(prodName(m->productId));
            row.cells.push_back(m->type == "IN" ? "In" : "Out");
            row.cells.push_back(to_string(m->qty));
            row.cells.push_back(m->reason);
            ctStockMove.rows.push_back(row);
        }
        ctRefresh(&ctStockMove);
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
    pg.c1 = pCombo(pg, X0, 174, 240, "All delivery statuses|Pending|Shipped|Delivered|Cancelled");

    ctSales.padX = 16;
    ctSales.hdrH = 42;
    ctSales.rowH = 50;
    ctSales.btnH = 30;
    ctSales.btnGap = 6;
    ctSales.emptyText = "No sales found.";
    ctSales.actionsTitle = "Actions";
    ctSales.cols.clear();
    ctSales.cols.push_back(ctCol("Sale", 52));
    ctSales.cols.push_back(ctCol("Date", 94));
    ctSales.cols.push_back(ctCol("Customer", 174, true));
    ctSales.cols.push_back(ctCol("Product", 142));
    ctSales.cols.push_back(ctCol("Qty", 42));
    ctSales.cols.push_back(ctCol("Total", 82));
    ctSales.cols.push_back(ctCol("Delivery", 78, false, true));
    createCardTable(pg, ctSales, X0, 214, CW, 332);

    ctSales.onBtn = [](int row, int btn) {
        if (row < 0 || row >= (int)ctSales.rows.size()) return;
        Order* o = findOrder(ctSales.rows[row].id);
        if (!o) return;
        if (btn == 0) {
            if (o->status != "pending") { warnBox("Only pending sales can be marked as shipped."); return; }
            o->status = "shipped";
            refreshAll();
            setStatus("Sale " + o->id + " marked as shipped.");
        } else if (btn == 1) {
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
        } else if (btn == 2) {
            if (o->status != "pending" && o->status != "shipped") { warnBox("Only pending or shipped sales can be cancelled."); return; }
            if (!confirmBox("Cancel this sale and return the stock?")) return;
            o->status = "cancelled";
            string err;
            sm.stockIn(o->pid, o->qty, "Return", err);
            refreshAll();
            setStatus("Sale " + o->id + " cancelled and stock returned.");
        }
    };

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
        ctSales.rows.clear();
        for (size_t i = 0; i < a.size(); i++) {
            string st = a[i].status;
            st[0] = (char)toupper(st[0]);
            CTRow row;
            row.id = a[i].id;
            row.cells.push_back(a[i].id);
            row.cells.push_back(a[i].date);
            row.cells.push_back(cliName(a[i].cid));
            row.cells.push_back(prodName(a[i].pid));
            row.cells.push_back(to_string(a[i].qty));
            row.cells.push_back(fmtMoney(a[i].qty * a[i].price));
            row.cells.push_back(st);
            row.btns.push_back(ctBtn("Ship", 56));
            row.btns.push_back(ctBtn("Deliver", 68));
            row.btns.push_back(ctBtn("Cancel", 64, true));
            ctSales.rows.push_back(row);
        }
        ctRefresh(&ctSales);
    };

    pBtn(pg, "+ New Sale", X0 + CW - 160, 170, 160, 0, []() {
        if (saleForm("")) { refreshAll(); setStatus("Sale recorded (delivery: pending)."); }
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
    ctFinance.padX = 16;
    ctFinance.hdrH = 38;
    ctFinance.rowH = 44;
    ctFinance.btnH = 28;
    ctFinance.btnGap = 6;
    ctFinance.emptyText = "No transactions yet.";
    ctFinance.actionsTitle = "Actions";
    ctFinance.cols.clear();
    ctFinance.cols.push_back(ctCol("ID", 54));
    ctFinance.cols.push_back(ctCol("Date", 96));
    ctFinance.cols.push_back(ctCol("Type", 80, false, true));
    ctFinance.cols.push_back(ctCol("Description", 268, true));
    ctFinance.cols.push_back(ctCol("Supplier / Client", 180));
    ctFinance.cols.push_back(ctCol("Amount", 106));
    createCardTable(pg, ctFinance, X0, 334, CW, 174);

    ctFinance.onBtn = [](int row, int btn) {
        if (btn != 0 || row < 0 || row >= (int)ctFinance.rows.size()) return;
        string id = ctFinance.rows[row].id;
        size_t idx = txns.size();
        for (size_t i = 0; i < txns.size(); i++) if (txns[i].id == id) idx = i;
        if (idx == txns.size()) return;
        if (!confirmBox("Delete this transaction?")) return;
        txns.erase(txns.begin() + idx);
        refreshAll();
        setStatus("Transaction deleted.");
    };

    pg.refresh = []() {
        vector<Txn> a = txns;
        stable_sort(a.begin(), a.end(), [](const Txn& x, const Txn& y) { return x.date > y.date; });
        ctFinance.rows.clear();
        for (size_t i = 0; i < a.size(); i++) {
            string who = !a[i].sid.empty() ? supName(a[i].sid) : !a[i].cid.empty() ? cliName(a[i].cid) : "-";
            CTRow row;
            row.id = a[i].id;
            row.cells.push_back(a[i].id);
            row.cells.push_back(a[i].date);
            row.cells.push_back(a[i].type == "income" ? "Income" : "Outcome");
            row.cells.push_back(a[i].note);
            row.cells.push_back(who);
            row.cells.push_back(fmtMoney(a[i].amount));
            row.btns.push_back(ctBtn("Delete", 64, true));
            ctFinance.rows.push_back(row);
        }
        ctRefresh(&ctFinance);
    };

    pBtn(pg, "+ Add transaction", X0, 516, 180, 0, []() { addTxnAction(); });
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
    case PG_SUP: paintCard(dc, X0, 74, 230, 36); break;
    case PG_CLI: paintCard(dc, X0, 74, 280, 36); break;
    case PG_PRO: paintCard(dc, X0, PROD_SEARCH_Y, PROD_SEARCH_W, PROD_SEARCH_H); break;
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

    WNDCLASSA pc;
    ZeroMemory(&pc, sizeof(pc));
    pc.lpfnWndProc = ProdCardProc;
    pc.hInstance = hi;
    pc.hCursor = LoadCursorA(NULL, (LPCSTR)IDC_ARROW);
    pc.hbrBackground = brBg;
    pc.lpszClassName = "StockHubProdCard";
    RegisterClassA(&pc);

    WNDCLASSA tc;
    ZeroMemory(&tc, sizeof(tc));
    tc.lpfnWndProc = CardTableProc;
    tc.hInstance = hi;
    tc.hCursor = LoadCursorA(NULL, (LPCSTR)IDC_ARROW);
    tc.hbrBackground = brBg;
    tc.lpszClassName = "StockHubCardTable";
    RegisterClassA(&tc);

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