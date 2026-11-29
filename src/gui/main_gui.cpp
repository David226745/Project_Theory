// main_gui.cpp - native Win32 desktop interface for the MiniPy to C++ translator.
//
// Project brief 4.5: display the automaton, tokens, derivation tree and the
// translation; implement a GUI in C++; draw automata and their transitions.
//
// The window has a source editor on the left and six tabs on the right:
//   Generated C++ | Run output | Tokens | Derivation tree | Symbol table | Diagnostics | Automaton
// All compiler work is done by the GUI-independent core (src/core); this file
// only collects input, calls compileMiniPy() and shows the results.
//
// Keyboard: F5 = Translate, F6 = Run (compile the C++ with g++ and run it), Ctrl+S = Save C++, Ctrl+O = Open source.
#ifndef UNICODE
#define UNICODE
#endif
#ifndef _UNICODE
#define _UNICODE
#endif
#include <windows.h>
#include <commctrl.h>
#include <commdlg.h>
#include <objidl.h>
#include <gdiplus.h>
#include <shellapi.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <functional>
#include <map>
#include <sstream>
#include <string>
#include <vector>

#include "../core/Compiler.h"

using namespace minipy;

namespace {

// ------------------------------------------------------------------ ids
enum : int {
    IDC_OPEN = 100, IDC_TRANSLATE, IDC_SAVE, IDC_DEMO, IDC_STATUS,
    IDC_SRC_LABEL, IDC_SOURCE, IDC_CARET,
    IDC_TABS,
    IDC_CPP, IDC_TOKENS, IDC_TREE, IDC_EXPAND, IDC_COLLAPSE,
    IDC_SYMBOLS, IDC_TRACE_LABEL, IDC_TRACE, IDC_DIAGS,
    IDC_AUT_LIST, IDC_AUT_ID_LABEL, IDC_AUT_ID, IDC_AUT_TEMPLATE, IDC_AUT_INSERT,
    IDC_AUT_FIND, IDC_AUT_DELETE, IDC_AUT_STATUS, IDC_AUT_DEF, IDC_AUT_VIEW,
    IDC_TREE_MODE, IDC_TREE_COMPACT, IDC_TREE_DRAW,
    IDC_RUN, IDC_RUN_IN_LABEL, IDC_RUN_IN, IDC_RUN_OUT,
    IDT_CARET = 1
};

enum Page { PAGE_CPP, PAGE_RUN, PAGE_TOKENS, PAGE_TREE, PAGE_SYMBOLS, PAGE_DIAGS, PAGE_AUTOMATON, PAGE_COUNT };

// ------------------------------------------------------------------ state
HINSTANCE g_inst;
HWND g_main, g_btnOpen, g_btnTranslate, g_btnSave, g_btnDemo, g_btnRun, g_status;
HWND g_runInLabel, g_runIn, g_runOut;  // Run output tab: program input and output
HWND g_srcLabel, g_source, g_caret, g_tabs;
HWND g_cpp, g_tokens, g_tree, g_btnExpand, g_btnCollapse, g_symbols, g_traceLabel, g_trace, g_diags;
HWND g_treeDraw, g_btnTreeMode, g_chkCompact;
bool g_treeDrawing = true;  // Derivation tree tab: drawing (true) or expandable list
bool g_treeCompact = true;  // drawing hides epsilon leaves and one-child chains
HWND g_autList, g_autIdLabel, g_autId, g_autTemplate, g_autInsert, g_autFind, g_autDelete,
    g_autStatus, g_autDef, g_autView;
HFONT g_uiFont, g_monoFont, g_smallFont, g_boldFont;
double g_scale = 1.0;
int g_page = PAGE_CPP;

AutomatonStore g_store;
int g_selectedId = 0;  // automaton used by the lexer (0 = none)
std::string g_lastCpp; // empty when the last translation failed
CompileResult g_last;  // results of the last translation (for go-to-error)

int S(int v) { return static_cast<int>(std::lround(v * g_scale)); }

// ------------------------------------------------------------------ text helpers
std::wstring widen(const std::string& s) {
    if (s.empty()) return L"";
    int n = MultiByteToWideChar(CP_UTF8, 0, s.data(), static_cast<int>(s.size()), nullptr, 0);
    std::wstring w(n, L'\0');
    MultiByteToWideChar(CP_UTF8, 0, s.data(), static_cast<int>(s.size()), &w[0], n);
    return w;
}

std::string narrow(const std::wstring& w) {
    if (w.empty()) return "";
    int n = WideCharToMultiByte(CP_UTF8, 0, w.data(), static_cast<int>(w.size()), nullptr, 0,
                                nullptr, nullptr);
    std::string s(n, '\0');
    WideCharToMultiByte(CP_UTF8, 0, w.data(), static_cast<int>(w.size()), &s[0], n, nullptr,
                        nullptr);
    return s;
}

// "\n" -> "\r\n" for EDIT controls.
std::wstring toEditText(const std::string& s) {
    std::string out;
    for (char c : s) {
        if (c == '\n') out += "\r\n";
        else if (c != '\r') out += c;
    }
    return widen(out);
}

std::wstring getText(HWND h) {
    int n = GetWindowTextLengthW(h);
    std::wstring w(n + 1, L'\0');
    GetWindowTextW(h, &w[0], n + 1);
    w.resize(n);
    return w;
}

// Editor contents as UTF-8 with "\n" line endings (the compiler's input).
std::string sourceText() {
    std::string s = narrow(getText(g_source)), out;
    for (char c : s)
        if (c != '\r') out += c;
    return out;
}

void setStatus(const std::wstring& s) { SetWindowTextW(g_status, s.c_str()); }

std::string escapeLexeme(const Token& t) {
    if (t.kind == TokenKind::Newline) return t.synthetic ? "\\n (added at end of file)" : "\\n";
    if (t.kind == TokenKind::EndOfInput) return "$ (end of input)";
    std::string out;
    for (char c : t.lexeme) out += (c == '\t') ? std::string("\\t") : std::string(1, c);
    return out;
}

// ------------------------------------------------------------------ list views
void lvColumns(HWND lv, const std::vector<std::pair<const wchar_t*, int>>& cols) {
    LVCOLUMNW c{};
    c.mask = LVCF_TEXT | LVCF_WIDTH | LVCF_SUBITEM;
    for (size_t i = 0; i < cols.size(); ++i) {
        c.pszText = const_cast<wchar_t*>(cols[i].first);
        c.cx = S(cols[i].second);
        c.iSubItem = static_cast<int>(i);
        ListView_InsertColumn(lv, static_cast<int>(i), &c);
    }
}

void lvAddRow(HWND lv, const std::vector<std::wstring>& cells) {
    LVITEMW it{};
    it.mask = LVIF_TEXT;
    it.iItem = ListView_GetItemCount(lv);
    it.pszText = const_cast<wchar_t*>(cells[0].c_str());
    int row = ListView_InsertItem(lv, &it);
    for (size_t i = 1; i < cells.size(); ++i)
        ListView_SetItemText(lv, row, static_cast<int>(i), const_cast<wchar_t*>(cells[i].c_str()));
}

// ------------------------------------------------------------------ derivation tree view
void addTreeNode(HWND tv, HTREEITEM parent, const ParseNode& n) {
    std::wstring text = widen(describeNode(n));
    TVINSERTSTRUCTW ins{};
    ins.hParent = parent;
    ins.hInsertAfter = TVI_LAST;
    ins.item.mask = TVIF_TEXT;
    ins.item.pszText = const_cast<wchar_t*>(text.c_str());
    HTREEITEM item = reinterpret_cast<HTREEITEM>(
        SendMessageW(tv, TVM_INSERTITEMW, 0, reinterpret_cast<LPARAM>(&ins)));
    for (const auto& c : n.children) addTreeNode(tv, item, *c);
}

void expandAll(HWND tv, HTREEITEM item, UINT code) {
    while (item) {
        TreeView_Expand(tv, item, code);
        expandAll(tv, TreeView_GetChild(tv, item), code);
        item = TreeView_GetNextSibling(tv, item);
    }
}

// ------------------------------------------------------------------ automaton list
void refreshAutomatonList() {
    SendMessageW(g_autList, LB_RESETCONTENT, 0, 0);
    int selIndex = -1;
    for (int i = 0; i < g_store.count(); ++i) {
        const Automaton& a = g_store.at(i);
        std::wstring s = L"#" + std::to_wstring(a.id) + L"  " + widen(a.name) + L"  (" +
                         std::to_wstring(a.states.size()) + L" states)";
        int idx = static_cast<int>(SendMessageW(g_autList, LB_ADDSTRING, 0, reinterpret_cast<LPARAM>(s.c_str())));
        SendMessageW(g_autList, LB_SETITEMDATA, idx, a.id);
        if (a.id == g_selectedId) selIndex = idx;
    }
    SendMessageW(g_autList, LB_SETCURSEL, selIndex, 0);
}

void layoutAutomaton();  // automaton diagram section below

void selectAutomaton(int id) {
    g_selectedId = g_store.find(id) ? id : 0;
    refreshAutomatonList();
    const Automaton* a = g_store.find(g_selectedId);
    SetWindowTextW(g_autDef, a ? toEditText(a->formalDefinition()).c_str() : L"No automaton selected.");
    layoutAutomaton();
    InvalidateRect(g_autView, nullptr, TRUE);
}

void autStatus(const std::wstring& s) { SetWindowTextW(g_autStatus, s.c_str()); }

bool readId(int* id) {
    std::wstring w = getText(g_autId);
    if (w.empty()) return false;
    for (wchar_t c : w)
        if (c < L'0' || c > L'9') return false;
    if (w.size() > 6) return false;
    *id = std::stoi(w);
    return true;
}

void onInsert() {
    int id;
    if (!readId(&id)) { autStatus(L"Enter a positive integer ID first."); return; }
    int t = static_cast<int>(SendMessageW(g_autTemplate, CB_GETCURSEL, 0, 0));
    if (t < 0) t = 0;
    Automaton a = makeAutomaton(static_cast<AutomatonTemplate>(t), id);
    std::string why;
    AutomatonStore::Result r = g_store.insert(a, &why);
    if (r == AutomatonStore::Result::Ok) {
        selectAutomaton(id);
        autStatus(L"Inserted automaton #" + std::to_wstring(id) + L" (" + widen(a.name) +
                  L"). It is now used by the lexer.");
    } else {
        autStatus(L"Insert failed: " + widen(why));
    }
}

void onFind() {
    int id;
    if (!readId(&id)) { autStatus(L"Enter a positive integer ID first."); return; }
    if (const Automaton* a = g_store.find(id)) {
        selectAutomaton(id);
        autStatus(L"Found automaton #" + std::to_wstring(id) + L" at array index " +
                  std::to_wstring(g_store.indexOf(id)) + L": " + widen(a->name) +
                  L". It is now used by the lexer.");
    } else {
        autStatus(L"No automaton has ID " + std::to_wstring(id) + L".");
    }
}

void onDelete() {
    int id;
    if (!readId(&id)) { autStatus(L"Enter a positive integer ID first."); return; }
    if (g_store.remove(id) != AutomatonStore::Result::Ok) {
        autStatus(L"Delete failed: no automaton has ID " + std::to_wstring(id) + L".");
        return;
    }
    std::wstring msg = L"Deleted automaton #" + std::to_wstring(id) + L".";
    if (id == g_selectedId) {
        int next = g_store.count() > 0 ? g_store.at(0).id : 0;
        selectAutomaton(next);
        msg += next ? L" The lexer now uses #" + std::to_wstring(next) + L"."
                    : L" No automaton is left; Translate will report an error.";
    } else {
        refreshAutomatonList();
    }
    autStatus(msg);
}

// ------------------------------------------------------------------ derivation tree drawing
// Draws the derivation tree top-down (root at the top, a line to each child), from
// the same ParseNode tree the parser built. Leaves are placed left to right in the
// order of the program text; each parent is centred above its children.
// "Compact" hides epsilon leaves and NEWLINE/INDENT/DEDENT, and folds a nonterminal
// that has a single nonterminal child into that child (Expr -> AndExpr -> ... -> Sum
// is drawn as Sum), so that long programs stay readable.
struct DrawNode {
    std::wstring top, bottom;  // two text lines in the box
    int kind = 0;              // 0 nonterminal, 1 terminal (token), 2 epsilon
    std::vector<int> kids;
    double slot = 0;           // horizontal position, in leaf slots
    int depth = 0;
};
std::vector<DrawNode> g_draw;
int g_drawRoot = -1;
double g_slotW = 100, g_levelH = 60, g_boxH = 34;
int g_drawW = 0, g_drawH = 0, g_scrollX = 0, g_scrollY = 0;

std::wstring shorten(const std::wstring& s, size_t n) {
    return s.size() <= n ? s : s.substr(0, n - 1) + L"…";
}

int buildDraw(const ParseNode& n, bool compact, bool isRoot = false) {
    if (n.epsilon) {
        if (compact) return -1;
        DrawNode d;
        d.top = L"ε";
        d.kind = 2;
        g_draw.push_back(d);
        return static_cast<int>(g_draw.size()) - 1;
    }
    if (n.terminal) {
        const TokenKind k = n.token.kind;
        if (compact && (k == TokenKind::Newline || k == TokenKind::Indent || k == TokenKind::Dedent))
            return -1;
        DrawNode d;
        d.kind = 1;
        d.top = widen(n.label);
        if (k == TokenKind::Identifier || k == TokenKind::Integer || k == TokenKind::Double ||
            k == TokenKind::Float || k == TokenKind::String)
            d.bottom = shorten(widen(n.token.lexeme), 16);
        g_draw.push_back(d);
        return static_cast<int>(g_draw.size()) - 1;
    }
    std::vector<int> kids;
    for (const auto& c : n.children) {
        const int k = buildDraw(*c, compact);
        if (k >= 0) kids.push_back(k);
    }
    if (compact) {
        if (kids.empty()) return -1;
        if (kids.size() == 1 && g_draw[kids[0]].kind == 0 && !isRoot) return kids[0];
    }
    DrawNode d;
    d.top = widen(n.label);
    d.bottom = L"p" + std::to_wstring(n.production);
    d.kids = kids;
    g_draw.push_back(d);
    return static_cast<int>(g_draw.size()) - 1;
}

void layoutDraw(int i, int depth, double& nextLeaf, int& maxDepth) {
    DrawNode& d = g_draw[i];
    d.depth = depth;
    maxDepth = std::max(maxDepth, depth);
    if (d.kids.empty()) {
        d.slot = nextLeaf;
        nextLeaf += 1;
        return;
    }
    for (int k : d.kids) layoutDraw(k, depth + 1, nextLeaf, maxDepth);
    g_draw[i].slot = (g_draw[d.kids.front()].slot + g_draw[d.kids.back()].slot) / 2;
}

void updateTreeScrollbars() {
    RECT rc;
    GetClientRect(g_treeDraw, &rc);
    g_scrollX = std::max(0, std::min(g_scrollX, g_drawW - static_cast<int>(rc.right)));
    g_scrollY = std::max(0, std::min(g_scrollY, g_drawH - static_cast<int>(rc.bottom)));
    SCROLLINFO si{};
    si.cbSize = sizeof si;
    si.fMask = SIF_RANGE | SIF_PAGE | SIF_POS;
    si.nMin = 0;
    si.nMax = std::max(0, g_drawW - 1);
    si.nPage = static_cast<UINT>(rc.right);
    si.nPos = g_scrollX;
    SetScrollInfo(g_treeDraw, SB_HORZ, &si, TRUE);
    si.nMax = std::max(0, g_drawH - 1);
    si.nPage = static_cast<UINT>(rc.bottom);
    si.nPos = g_scrollY;
    SetScrollInfo(g_treeDraw, SB_VERT, &si, TRUE);
}

void rebuildTreeDrawing() {
    g_draw.clear();
    g_drawRoot = -1;
    g_drawW = g_drawH = g_scrollX = g_scrollY = 0;
    if (g_last.parseOk && g_last.tree) {
        g_drawRoot = buildDraw(*g_last.tree, g_treeCompact, /*isRoot=*/true);
        if (g_drawRoot >= 0) {
            double nextLeaf = 0;
            int maxDepth = 0;
            layoutDraw(g_drawRoot, 0, nextLeaf, maxDepth);
            // Every slot is as wide as the widest box.
            HDC dc = GetDC(g_treeDraw);
            HGDIOBJ old = SelectObject(dc, g_smallFont);
            int widest = S(30);
            SIZE sz;
            for (const DrawNode& d : g_draw) {
                GetTextExtentPoint32W(dc, d.top.c_str(), static_cast<int>(d.top.size()), &sz);
                widest = std::max(widest, static_cast<int>(sz.cx));
                GetTextExtentPoint32W(dc, d.bottom.c_str(), static_cast<int>(d.bottom.size()), &sz);
                widest = std::max(widest, static_cast<int>(sz.cx));
            }
            GetTextExtentPoint32W(dc, L"Ag", 2, &sz);
            SelectObject(dc, old);
            ReleaseDC(g_treeDraw, dc);
            g_slotW = widest + S(22);
            g_boxH = 2 * sz.cy + S(8);
            g_levelH = g_boxH + S(26);
            g_drawW = static_cast<int>(nextLeaf * g_slotW) + 2 * S(16);
            g_drawH = static_cast<int>((maxDepth + 1) * g_levelH) + 2 * S(16);
            // Start with the root (Program) in the middle of the view.
            RECT view;
            GetClientRect(g_treeDraw, &view);
            g_scrollX = static_cast<int>(S(16) + g_draw[g_drawRoot].slot * g_slotW + g_slotW / 2 -
                                         view.right / 2.0);
        }
    }
    updateTreeScrollbars();
    InvalidateRect(g_treeDraw, nullptr, FALSE);
}

void paintTreeDrawing(HDC dc, RECT rc) {
    FillRect(dc, &rc, static_cast<HBRUSH>(GetStockObject(WHITE_BRUSH)));
    SetBkMode(dc, TRANSPARENT);
    SelectObject(dc, g_uiFont);
    if (g_drawRoot < 0) {
        const wchar_t* msg = L"No derivation tree: translate a program that has no lexical or syntax error.";
        TextOutW(dc, S(10), S(10), msg, static_cast<int>(wcslen(msg)));
        return;
    }
    const double margin = S(16);
    auto cx = [&](const DrawNode& d) { return margin + d.slot * g_slotW + g_slotW / 2 - g_scrollX; };
    auto cy = [&](const DrawNode& d) { return margin + d.depth * g_levelH - g_scrollY; };
    const double halfW = (g_slotW - S(14)) / 2;

    // Lines from each parent's bottom edge to each child's top edge.
    HPEN linePen = CreatePen(PS_SOLID, std::max(1, S(1)), RGB(110, 110, 130));
    HGDIOBJ oldPen = SelectObject(dc, linePen);
    for (const DrawNode& d : g_draw) {
        for (int k : d.kids) {
            const DrawNode& c = g_draw[k];
            MoveToEx(dc, static_cast<int>(cx(d)), static_cast<int>(cy(d) + g_boxH), nullptr);
            LineTo(dc, static_cast<int>(cx(c)), static_cast<int>(cy(c)));
        }
    }
    // Boxes: blue = nonterminal (with its production), green = token, grey = epsilon.
    HPEN boxPen = CreatePen(PS_SOLID, std::max(1, S(1)), RGB(60, 60, 80));
    SelectObject(dc, boxPen);
    SelectObject(dc, g_smallFont);
    SIZE sz;
    for (const DrawNode& d : g_draw) {
        const int left = static_cast<int>(cx(d) - halfW), top = static_cast<int>(cy(d));
        if (left > rc.right || left + 2 * halfW < 0 || top > rc.bottom || top + g_boxH < 0) continue;
        COLORREF fill = d.kind == 0 ? RGB(219, 232, 255) : d.kind == 1 ? RGB(214, 244, 214) : RGB(238, 238, 238);
        HBRUSH b = CreateSolidBrush(fill);
        HGDIOBJ oldBrush = SelectObject(dc, b);
        RoundRect(dc, left, top, static_cast<int>(left + 2 * halfW), static_cast<int>(top + g_boxH), S(8), S(8));
        SelectObject(dc, oldBrush);
        DeleteObject(b);
        const bool twoLines = !d.bottom.empty();
        GetTextExtentPoint32W(dc, d.top.c_str(), static_cast<int>(d.top.size()), &sz);
        const int lineH = sz.cy;
        const int y1 = twoLines ? top + S(4) : static_cast<int>(top + (g_boxH - lineH) / 2);
        SetTextColor(dc, RGB(0, 0, 0));
        TextOutW(dc, static_cast<int>(cx(d) - sz.cx / 2.0), y1, d.top.c_str(), static_cast<int>(d.top.size()));
        if (twoLines) {
            GetTextExtentPoint32W(dc, d.bottom.c_str(), static_cast<int>(d.bottom.size()), &sz);
            SetTextColor(dc, d.kind == 0 ? RGB(40, 70, 170) : RGB(20, 110, 40));
            TextOutW(dc, static_cast<int>(cx(d) - sz.cx / 2.0), y1 + lineH, d.bottom.c_str(),
                     static_cast<int>(d.bottom.size()));
        }
    }
    SelectObject(dc, oldPen);
    DeleteObject(linePen);
    DeleteObject(boxPen);
}

LRESULT CALLBACK TreeViewProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
        case WM_PAINT: {
            PAINTSTRUCT ps;
            HDC dc = BeginPaint(hwnd, &ps);
            RECT rc;
            GetClientRect(hwnd, &rc);
            HDC mem = CreateCompatibleDC(dc);
            HBITMAP bmp = CreateCompatibleBitmap(dc, std::max(1L, rc.right), std::max(1L, rc.bottom));
            HGDIOBJ old = SelectObject(mem, bmp);
            paintTreeDrawing(mem, rc);
            BitBlt(dc, 0, 0, rc.right, rc.bottom, mem, 0, 0, SRCCOPY);
            SelectObject(mem, old);
            DeleteObject(bmp);
            DeleteDC(mem);
            EndPaint(hwnd, &ps);
            return 0;
        }
        case WM_ERASEBKGND:
            return 1;
        case WM_SIZE:
            updateTreeScrollbars();
            InvalidateRect(hwnd, nullptr, FALSE);
            return 0;
        case WM_HSCROLL:
        case WM_VSCROLL: {
            const bool horz = msg == WM_HSCROLL;
            SCROLLINFO si{};
            si.cbSize = sizeof si;
            si.fMask = SIF_ALL;
            GetScrollInfo(hwnd, horz ? SB_HORZ : SB_VERT, &si);
            int pos = si.nPos;
            switch (LOWORD(wp)) {
                case SB_LINELEFT: pos -= S(40); break;
                case SB_LINERIGHT: pos += S(40); break;
                case SB_PAGELEFT: pos -= static_cast<int>(si.nPage); break;
                case SB_PAGERIGHT: pos += static_cast<int>(si.nPage); break;
                case SB_THUMBTRACK:
                case SB_THUMBPOSITION: pos = si.nTrackPos; break;
            }
            (horz ? g_scrollX : g_scrollY) = pos;
            updateTreeScrollbars();
            InvalidateRect(hwnd, nullptr, FALSE);
            return 0;
        }
        case WM_MOUSEWHEEL: {
            const int delta = GET_WHEEL_DELTA_WPARAM(wp);
            const bool shift = (GET_KEYSTATE_WPARAM(wp) & MK_SHIFT) != 0;
            (shift ? g_scrollX : g_scrollY) -= delta * S(60) / WHEEL_DELTA;
            updateTreeScrollbars();
            InvalidateRect(hwnd, nullptr, FALSE);
            return 0;
        }
        case WM_LBUTTONDOWN:
            SetFocus(hwnd);  // so the mouse wheel scrolls the drawing
            return 0;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

// ------------------------------------------------------------------ translation
void clearResults() {
    SetWindowTextW(g_cpp, L"");
    ListView_DeleteAllItems(g_tokens);
    TreeView_DeleteAllItems(g_tree);
    ListView_DeleteAllItems(g_symbols);
    SetWindowTextW(g_trace, L"");
    ListView_DeleteAllItems(g_diags);
    g_lastCpp.clear();
    EnableWindow(g_btnSave, FALSE);
    SetWindowTextW(g_runOut, L"Press Run (F6). The generated C++ is compiled with g++ and run, and what "
                             L"it prints appears here.");
}

void showPage(int page);

void translate() {
    clearResults();
    const Automaton* dfa = g_store.find(g_selectedId);
    g_last = compileMiniPy(sourceText(), dfa, "editor");
    const CompileResult& r = g_last;
    rebuildTreeDrawing();  // empty drawing when the program did not parse

    if (r.lexOk) {
        int i = 1;
        for (const Token& t : r.tokens) {
            lvAddRow(g_tokens, {std::to_wstring(i++), widen(tokenKindName(t.kind)),
                                widen(escapeLexeme(t)), std::to_wstring(t.line),
                                std::to_wstring(t.column)});
        }
    }
    if (r.parseOk) {
        SendMessageW(g_tree, WM_SETREDRAW, FALSE, 0);
        addTreeNode(g_tree, TVI_ROOT, *r.tree);
        expandAll(g_tree, TreeView_GetRoot(g_tree), TVE_EXPAND);
        TreeView_EnsureVisible(g_tree, TreeView_GetRoot(g_tree));
        SendMessageW(g_tree, WM_SETREDRAW, TRUE, 0);
        for (const Symbol& s : r.symbols.entries) {
            lvAddRow(g_symbols, {widen(s.name), widen(typeName(s.type)),
                                 L"line " + std::to_wstring(s.line) + L", col " + std::to_wstring(s.column),
                                 widen(s.cppName.empty() ? "-" : s.cppName),
                                 std::to_wstring(s.assignments), std::to_wstring(s.uses)});
        }
        std::string trace;
        for (const std::string& line : r.attributeTrace) trace += line + "\n";
        SetWindowTextW(g_trace, toEditText(trace).c_str());
    }
    for (const Diagnostic& d : r.diagnostics) {
        lvAddRow(g_diags, {widen(phaseName(d.phase)), d.line ? std::to_wstring(d.line) : L"-",
                           d.line ? std::to_wstring(d.column) : L"-", widen(d.message)});
    }

    if (r.ok) {
        g_lastCpp = r.cpp;
        SetWindowTextW(g_cpp, toEditText(r.cpp).c_str());
        EnableWindow(g_btnSave, TRUE);
        setStatus(L"Translation succeeded: " + std::to_wstring(r.tokens.size()) + L" tokens, " +
                  std::to_wstring(r.symbols.entries.size()) + L" variables. Lexer automaton #" +
                  std::to_wstring(g_selectedId) + L".");
        showPage(PAGE_CPP);
    } else {
        lvAddRow(g_diags, {L"", L"", L"", L"No C++ was generated (previous output cleared)."});
        const Diagnostic& d = r.diagnostics.front();
        std::wstring more = r.diagnostics.size() > 1
                                ? L"  (+" + std::to_wstring(r.diagnostics.size() - 1) + L" more)"
                                : L"";
        setStatus(L"Translation failed. " + widen(formatDiagnostic(d)) + more);
        showPage(PAGE_DIAGS);
    }
}

// ------------------------------------------------------------------ run (F6)
// Run is not a compiler phase: it hands our output to a real C++ compiler (g++) to
// show that the translation works. It translates the editor text, writes the C++ to
// %TEMP%\minipy_run\program.cpp, compiles it, runs program.exe with the text of the
// input box as its standard input, and shows what it printed. A program that runs
// longer than 5 seconds (e.g. "while True:") or prints more than 1 MB is stopped.
std::wstring findCompiler() {
    wchar_t buf[MAX_PATH];
    DWORD n = SearchPathW(nullptr, L"g++.exe", nullptr, MAX_PATH, buf, nullptr);
    return (n > 0 && n < MAX_PATH) ? std::wstring(buf) : std::wstring();
}

struct RunInfo {
    bool started = false, timedOut = false, tooMuch = false;
    DWORD exitCode = 0, ms = 0;
};

// Runs cmdLine with standard input from inFile and output (stdout + stderr) to outFile.
RunInfo runRedirected(std::wstring cmdLine, const std::wstring& inFile, const std::wstring& outFile,
                      DWORD timeoutMs) {
    RunInfo info;
    SECURITY_ATTRIBUTES sa{sizeof sa, nullptr, TRUE};
    HANDLE in = CreateFileW(inFile.c_str(), GENERIC_READ, FILE_SHARE_READ, &sa, OPEN_EXISTING, 0, nullptr);
    HANDLE out = CreateFileW(outFile.c_str(), GENERIC_WRITE, FILE_SHARE_READ, &sa, CREATE_ALWAYS, 0, nullptr);
    if (in == INVALID_HANDLE_VALUE || out == INVALID_HANDLE_VALUE) {
        if (in != INVALID_HANDLE_VALUE) CloseHandle(in);
        if (out != INVALID_HANDLE_VALUE) CloseHandle(out);
        return info;
    }
    STARTUPINFOW si{};
    si.cb = sizeof si;
    si.dwFlags = STARTF_USESTDHANDLES;
    si.hStdInput = in;
    si.hStdOutput = out;
    si.hStdError = out;
    PROCESS_INFORMATION pi{};
    const DWORD t0 = GetTickCount();
    info.started = CreateProcessW(nullptr, &cmdLine[0], nullptr, nullptr, TRUE, CREATE_NO_WINDOW, nullptr,
                                  nullptr, &si, &pi) != 0;
    CloseHandle(in);
    CloseHandle(out);
    if (!info.started) return info;
    for (;;) {
        if (WaitForSingleObject(pi.hProcess, 100) == WAIT_OBJECT_0) break;
        WIN32_FILE_ATTRIBUTE_DATA fa{};
        if (GetFileAttributesExW(outFile.c_str(), GetFileExInfoStandard, &fa) &&
            (fa.nFileSizeHigh > 0 || fa.nFileSizeLow > (1u << 20)))
            info.tooMuch = true;
        if (GetTickCount() - t0 > timeoutMs) info.timedOut = true;
        if (info.tooMuch || info.timedOut) {
            TerminateProcess(pi.hProcess, 1);
            WaitForSingleObject(pi.hProcess, 3000);
            break;
        }
    }
    GetExitCodeProcess(pi.hProcess, &info.exitCode);
    info.ms = GetTickCount() - t0;
    CloseHandle(pi.hProcess);
    CloseHandle(pi.hThread);
    return info;
}

std::string readFileText(const std::wstring& path, size_t limit) {
    std::ifstream f(std::filesystem::path(path), std::ios::binary);
    std::string s(limit, '\0');
    f.read(&s[0], static_cast<std::streamsize>(limit));
    s.resize(static_cast<size_t>(f.gcount()));
    std::replace(s.begin(), s.end(), '\0', ' ');
    return s;
}

std::wstring seconds(DWORD ms) {
    wchar_t buf[32];
    swprintf(buf, 32, L"%.2f s", ms / 1000.0);
    return buf;
}

void runProgram() {
    translate();
    if (!g_last.ok) {
        setStatus(L"Run: fix the error first (see Diagnostics). Nothing was run.");
        return;
    }
    showPage(PAGE_RUN);
    const std::wstring gxx = findCompiler();
    if (gxx.empty()) {
        SetWindowTextW(g_runOut, L"g++ was not found on PATH, so the C++ cannot be compiled here.\r\n"
                                 L"Install MinGW-w64 (for example WinLibs) or use Save C++... and compile it "
                                 L"with any C++17 compiler.");
        setStatus(L"Run: g++ not found.");
        return;
    }
    wchar_t tmp[MAX_PATH];
    GetTempPathW(MAX_PATH, tmp);
    const std::wstring dir = std::wstring(tmp) + L"minipy_run\\";
    CreateDirectoryW(dir.c_str(), nullptr);
    const std::wstring cpp = dir + L"program.cpp", exe = dir + L"program.exe";
    const std::wstring inTxt = dir + L"input.txt", log = dir + L"compile.txt", outTxt = dir + L"output.txt";
    {
        std::ofstream f(std::filesystem::path(cpp), std::ios::binary);
        f << g_last.cpp;
        std::string input = narrow(getText(g_runIn));
        input.erase(std::remove(input.begin(), input.end(), '\r'), input.end());
        if (!input.empty() && input.back() != '\n') input += '\n';
        std::ofstream in(std::filesystem::path(inTxt), std::ios::binary);
        in << input;
    }
    DeleteFileW(exe.c_str());

    EnableWindow(g_btnRun, FALSE);
    HCURSOR oldCursor = SetCursor(LoadCursorW(nullptr, IDC_WAIT));
    SetWindowTextW(g_runOut, L"Compiling the generated C++ with g++ ...");
    setStatus(L"Run: compiling with g++ ...");
    UpdateWindow(g_main);
    UpdateWindow(g_runOut);

    std::wstring text = L"> g++ -std=c++17 program.cpp -o program.exe\r\n";
    RunInfo c = runRedirected(L"\"" + gxx + L"\" -std=c++17 -static -o \"" + exe + L"\" \"" + cpp + L"\"",
                              inTxt, log, 120000);
    if (!c.started || c.exitCode != 0 || GetFileAttributesW(exe.c_str()) == INVALID_FILE_ATTRIBUTES) {
        text += toEditText(readFileText(log, 20000));
        text += L"\r\n[g++ could not compile the generated C++. The source is in " + cpp + L"]";
        SetWindowTextW(g_runOut, text.c_str());
        setStatus(L"Run: g++ reported an error (see Run output).");
    } else {
        text += L"  (compiled in " + seconds(c.ms) + L")\r\n> program.exe\r\n\r\n";
        setStatus(L"Run: running program.exe ...");
        UpdateWindow(g_main);
        RunInfo r = runRedirected(L"\"" + exe + L"\"", inTxt, outTxt, 5000);
        std::string out = readFileText(outTxt, 200000);
        text += toEditText(out);
        if (!out.empty() && out.back() != '\n') text += L"\r\n";
        text += L"\r\n";
        if (!r.started) text += L"[program.exe could not be started]";
        else if (r.timedOut) text += L"[stopped after 5 seconds: the program did not finish (endless loop?)]";
        else if (r.tooMuch) text += L"[stopped: the program printed more than 1 MB]";
        else text += L"[program finished in " + seconds(r.ms) + L", exit code " + std::to_wstring(r.exitCode) + L"]";
        const std::string src = sourceText();
        if (getText(g_runIn).empty() && src.find("input(") != std::string::npos)
            text += L"\r\n[this program reads input(): type the values in the box above and press Run again]";
        SetWindowTextW(g_runOut, text.c_str());
        setStatus(r.started && !r.timedOut && !r.tooMuch ? L"Run: program finished. Output is in the Run output tab."
                                                         : L"Run: program was stopped (see Run output).");
    }
    SetCursor(oldCursor);
    EnableWindow(g_btnRun, TRUE);
}

void gotoSource(int line, int column) {
    if (line <= 0) return;
    LRESULT start = SendMessageW(g_source, EM_LINEINDEX, line - 1, 0);
    if (start < 0) return;
    LRESULT pos = start + std::max(0, column - 1);
    SendMessageW(g_source, EM_SETSEL, pos, pos);
    SendMessageW(g_source, EM_SCROLLCARET, 0, 0);
    SetFocus(g_source);
}

// ------------------------------------------------------------------ files
void saveCpp() {
    if (g_lastCpp.empty()) {
        setStatus(L"Nothing to save: translate a valid program first.");
        return;
    }
    wchar_t file[MAX_PATH] = L"translated.cpp";
    OPENFILENAMEW ofn{};
    ofn.lStructSize = sizeof ofn;
    ofn.hwndOwner = g_main;
    ofn.lpstrFilter = L"C++ source (*.cpp)\0*.cpp\0All files (*.*)\0*.*\0";
    ofn.lpstrFile = file;
    ofn.nMaxFile = MAX_PATH;
    ofn.lpstrDefExt = L"cpp";
    ofn.Flags = OFN_OVERWRITEPROMPT | OFN_PATHMUSTEXIST;
    if (!GetSaveFileNameW(&ofn)) return;
    std::ofstream out(file, std::ios::binary);
    out << g_lastCpp;
    setStatus(out ? L"Saved " + std::wstring(file) : L"Could not write " + std::wstring(file));
}

void openSource() {
    wchar_t file[MAX_PATH] = L"";
    OPENFILENAMEW ofn{};
    ofn.lStructSize = sizeof ofn;
    ofn.hwndOwner = g_main;
    ofn.lpstrFilter = L"MiniPy source (*.minipy;*.py;*.txt)\0*.minipy;*.py;*.txt\0All files (*.*)\0*.*\0";
    ofn.lpstrFile = file;
    ofn.nMaxFile = MAX_PATH;
    ofn.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST;
    if (!GetOpenFileNameW(&ofn)) return;
    std::ifstream in(file, std::ios::binary);
    std::ostringstream ss;
    ss << in.rdbuf();
    std::string text = ss.str();
    if (text.size() >= 3 && text.compare(0, 3, "\xEF\xBB\xBF") == 0) text.erase(0, 3);  // BOM
    SetWindowTextW(g_source, toEditText(text).c_str());
    setStatus(L"Opened " + std::wstring(file) + L". Press Translate (F5).");
}

// ------------------------------------------------------------------ automaton diagram
// The DFA is drawn as "lanes", one per kind of token, so that no two arrows cross:
//   * The start state q0 is the tall blue bar on the left. Every arrow leaving it is
//     a transition from q0, drawn as a short horizontal arrow into its lane.
//   * Inside a lane, states sit in columns by their distance from q0 (breadth-first
//     depth) and follow the breadth-first tree: the first next state stays on the
//     same row, others branch down with an elbow arrow.
//   * A transition that is not part of that tree (going back, e.g. STR_ESC -> STR_BODY,
//     or into another lane, e.g. LEAD_DOT -> DOUBLE) points to a dashed copy of its
//     target, so the arrow stays short. A dashed box is the same state drawn again.
//   * Self-loops are a small arc on top of the box with their label above it.
//   * Lanes are grouped by token family on tinted bands (names, numbers, strings,
//     operators, punctuation, spacing). The view scrolls when it does not fit.
struct P2 { double x, y; };

void drawArrowHead(HDC dc, P2 tip, P2 dir) {
    double len = std::hypot(dir.x, dir.y);
    if (len < 1e-6) return;
    dir = {dir.x / len, dir.y / len};
    double a = S(8), w = S(4);
    POINT pts[3] = {
        {static_cast<LONG>(tip.x), static_cast<LONG>(tip.y)},
        {static_cast<LONG>(tip.x - dir.x * a - dir.y * w), static_cast<LONG>(tip.y - dir.y * a + dir.x * w)},
        {static_cast<LONG>(tip.x - dir.x * a + dir.y * w), static_cast<LONG>(tip.y - dir.y * a - dir.x * w)}};
    Polygon(dc, pts, 3);
}

struct AutBox {
    int state = -1;
    bool ghost = false;  // dashed copy of a state drawn elsewhere
    int depth = 0, row = 0;
    double x = 0, y = 0, hw = 0;
    std::wstring text, loop;  // loop = self-loop label ("" if none)
};
struct AutEdge { int from, to; std::wstring label; };
struct AutBand { std::wstring title; double top, bottom; COLORREF fill; };
struct AutLayout {
    bool valid = false;
    std::vector<AutBox> boxes;
    std::vector<AutEdge> edges;                          // inside lanes
    std::vector<std::pair<int, std::wstring>> starts;    // q0 -> box, label
    std::vector<AutBand> bands;
    double hh = 0, barX = 0, barW = 0, barTop = 0, barBottom = 0, startColW = 0;
    int width = 0, height = 0, startId = 0;
    std::wstring legend1, legend2;
};
AutLayout g_aut;
int g_autScrollX = 0, g_autScrollY = 0;

int tokenFamily(const std::string& rootName) {
    static const std::vector<std::vector<std::string>> fam = {
        {"IDENT"},
        {"INT", "LEAD_DOT", "FRAC_DOT", "DOUBLE"},
        {"STR_BODY", "STR1_BODY"},
        {"ASSIGN", "PLUS", "MINUS", "STAR", "SLASH", "PERCENT", "LT", "GT", "BANG"},
        {"LPAREN", "RPAREN", "COLON", "COMMA", "SEMI"},
        {"NEWLINE", "WS", "COMMENT"}};
    for (size_t f = 0; f < fam.size(); ++f)
        for (const std::string& n : fam[f])
            if (n == rootName) return static_cast<int>(f);
    return static_cast<int>(fam.size());  // other
}

void updateAutScrollbars() {
    RECT rc;
    GetClientRect(g_autView, &rc);
    g_autScrollX = std::max(0, std::min(g_autScrollX, g_aut.width - static_cast<int>(rc.right)));
    g_autScrollY = std::max(0, std::min(g_autScrollY, g_aut.height - static_cast<int>(rc.bottom)));
    SCROLLINFO si{};
    si.cbSize = sizeof si;
    si.fMask = SIF_RANGE | SIF_PAGE | SIF_POS;
    si.nMax = std::max(0, g_aut.width - 1);
    si.nPage = static_cast<UINT>(rc.right);
    si.nPos = g_autScrollX;
    SetScrollInfo(g_autView, SB_HORZ, &si, TRUE);
    si.nMax = std::max(0, g_aut.height - 1);
    si.nPage = static_cast<UINT>(rc.bottom);
    si.nPos = g_autScrollY;
    SetScrollInfo(g_autView, SB_VERT, &si, TRUE);
}

void layoutAutomaton() {
    g_aut = AutLayout{};
    g_autScrollX = g_autScrollY = 0;
    const Automaton* a = g_store.find(g_selectedId);
    if (!a || !g_autView) {
        updateAutScrollbars();
        return;
    }
    const int n = static_cast<int>(a->states.size());
    HDC dc = GetDC(g_autView);
    HGDIOBJ oldFont = SelectObject(dc, g_smallFont);
    auto textW = [&](const std::wstring& s) {
        SIZE sz{};
        GetTextExtentPoint32W(dc, s.c_str(), static_cast<int>(s.size()), &sz);
        return static_cast<double>(sz.cx);
    };
    SIZE tsz{};
    GetTextExtentPoint32W(dc, L"Ag", 2, &tsz);
    const double th = tsz.cy;

    // Parallel transitions merged into one labelled edge, kept in transition order.
    std::vector<std::pair<std::pair<int, int>, std::wstring>> merged;
    for (const DfaTransition& t : a->transitions) {
        auto it = std::find_if(merged.begin(), merged.end(),
                               [&](const auto& m) { return m.first.first == t.from && m.first.second == t.to; });
        if (it == merged.end()) merged.push_back({{t.from, t.to}, widen(t.label)});
        else it->second += L" | " + widen(t.label);
    }
    std::vector<int> depth(n, -1), parent(n, -1);
    depth[a->start] = 0;
    auto label = [&](int u, int v) {
        for (const auto& m : merged)
            if (m.first.first == u && m.first.second == v) return m.second;
        return std::wstring();
    };
    auto stateText = [&](int s) {
        return L"q" + std::to_wstring(a->states[s].id) + L" " + widen(a->states[s].name);
    };

    // Lanes: one per state reached straight from q0, ordered by token family.
    std::vector<int> roots;
    for (const auto& m : merged)
        if (m.first.first == a->start && m.first.second != a->start &&
            std::find(roots.begin(), roots.end(), m.first.second) == roots.end())
            roots.push_back(m.first.second);
    std::stable_sort(roots.begin(), roots.end(), [&](int x, int y) {
        int fx = tokenFamily(a->states[x].name), fy = tokenFamily(a->states[y].name);
        return fx != fy ? fx < fy : a->states[x].id < a->states[y].id;
    });
    // Breadth-first tree inside each lane, lane by lane: a state belongs to the first
    // lane that reaches it (so DOUBLE stays with INT; LEAD_DOT points to a copy).
    for (int r : roots) depth[r] = 1, parent[r] = a->start;
    for (int r : roots) {
        std::vector<int> order{r};
        for (size_t qi = 0; qi < order.size(); ++qi)
            for (const auto& m : merged)
                if (m.first.first == order[qi] && depth[m.first.second] < 0) {
                    depth[m.first.second] = depth[order[qi]] + 1;
                    parent[m.first.second] = order[qi];
                    order.push_back(m.first.second);
                }
    }

    // Place each lane as a small tree; returns the last row used.
    std::vector<int> rowFamily;
    std::function<int(int, int, int)> place = [&](int s, int d, int row) -> int {
        const int b = static_cast<int>(g_aut.boxes.size());
        AutBox box;
        box.state = s;
        box.depth = d;
        box.row = row;
        box.text = stateText(s);
        box.loop = label(s, s);
        g_aut.boxes.push_back(box);
        std::vector<int> real, ghosts;
        for (const auto& m : merged) {
            if (m.first.first != s || m.first.second == s) continue;
            (parent[m.first.second] == s ? real : ghosts).push_back(m.first.second);
        }
        std::stable_sort(real.begin(), real.end(), [&](int x, int y) {
            return a->states[x].accepting && !a->states[y].accepting;  // accepting path stays on the row
        });
        int last = row;
        bool first = true;
        for (int c : real) {
            const int r = first ? row : last + 1;
            first = false;
            const int cb = static_cast<int>(g_aut.boxes.size());
            g_aut.edges.push_back({b, cb, label(s, c)});
            last = std::max(last, place(c, d + 1, r));
        }
        for (int c : ghosts) {
            const int r = first ? row : last + 1;
            first = false;
            AutBox gb;
            gb.state = c;
            gb.ghost = true;
            gb.depth = d + 1;
            gb.row = r;
            gb.text = stateText(c);
            const int cb = static_cast<int>(g_aut.boxes.size());
            g_aut.boxes.push_back(gb);
            g_aut.edges.push_back({b, cb, label(s, c)});
            last = std::max(last, r);
        }
        return last;
    };
    int nextRow = 0;
    std::vector<std::pair<int, int>> laneRows;  // first row of each lane, family
    for (int r : roots) {
        const int f = tokenFamily(a->states[r].name);
        g_aut.starts.push_back({static_cast<int>(g_aut.boxes.size()), label(a->start, r)});
        const int last = place(r, 1, nextRow);
        for (int k = nextRow; k <= last; ++k) rowFamily.push_back(f);
        nextRow = last + 1;
    }
    // States that q0 cannot reach go in a lane of their own at the bottom.
    for (int s = 0; s < n; ++s) {
        if (depth[s] >= 0) continue;
        AutBox box;
        box.state = s;
        box.depth = 1;
        box.row = nextRow++;
        box.text = stateText(s) + L" (unreachable)";
        box.loop = label(s, s);
        g_aut.boxes.push_back(box);
        rowFamily.push_back(99);
    }

    // Sizes.
    const double hh = th / 2 + S(5);
    g_aut.hh = hh;
    int maxDepth = 1;
    for (AutBox& b : g_aut.boxes) {
        b.hw = textW(b.text) / 2 + S(9);
        maxDepth = std::max(maxDepth, b.depth);
    }
    std::vector<double> colHalf(maxDepth + 1, 0.0);
    for (const AutBox& b : g_aut.boxes) colHalf[b.depth] = std::max(colHalf[b.depth], b.hw);
    // Transition labels are drawn in bold so that one-character labels such as '.'
    // and ',' are easy to see.
    SelectObject(dc, g_boldFont);
    double edgeLabelW = 0, startLabelW = 0;
    for (const AutEdge& e : g_aut.edges) edgeLabelW = std::max(edgeLabelW, textW(e.label));
    for (const auto& s : g_aut.starts) startLabelW = std::max(startLabelW, textW(s.second));
    std::vector<double> loopW(g_aut.boxes.size(), 0.0);
    for (size_t i = 0; i < g_aut.boxes.size(); ++i) loopW[i] = textW(g_aut.boxes[i].loop);
    SelectObject(dc, g_smallFont);
    const double gap = std::max<double>(S(56), edgeLabelW + S(40));

    const double margin = S(14);
    g_aut.legend1 = L"Automaton #" + std::to_wstring(a->id) + L" - " + widen(a->name) + L" (" +
                    std::to_wstring(n) + L" states).  Blue bar = start state q0: every arrow leaving it "
                    L"reads one character from q0.";
    g_aut.legend2 = L"Green, double border = accepting (in F).  Dashed = the same state drawn again.  "
                    L"Arc on top = self-loop.";
    g_aut.barX = margin;
    g_aut.barW = th + S(14);
    g_aut.startColW = startLabelW + S(34);
    std::vector<double> colX(maxDepth + 1, 0.0);
    colX[1] = g_aut.barX + g_aut.barW + g_aut.startColW + colHalf[1];
    for (int d = 2; d <= maxDepth; ++d) colX[d] = colX[d - 1] + colHalf[d - 1] + gap + colHalf[d];

    // Rows: extra space above rows that have a self-loop; a header above each family.
    std::vector<bool> rowLoop(rowFamily.size(), false);
    for (const AutBox& b : g_aut.boxes)
        if (!b.loop.empty()) rowLoop[b.row] = true;
    const double loopR = S(9);
    const double headerH = th + S(8);
    std::vector<double> rowY(rowFamily.size(), 0.0);
    static const wchar_t* famTitle[] = {L"NAMES AND KEYWORDS", L"NUMBERS", L"STRINGS", L"OPERATORS",
                                        L"PUNCTUATION", L"SPACING, NEW LINES AND COMMENTS", L"OTHER"};
    static const COLORREF famFill[] = {RGB(234, 241, 255), RGB(255, 243, 228), RGB(235, 248, 236),
                                       RGB(244, 238, 255), RGB(231, 246, 248), RGB(242, 242, 244),
                                       RGB(242, 242, 244)};
    double y = margin + 2 * th + S(40);  // below the legend and the start arrow
    g_aut.barTop = y;
    for (size_t r = 0; r < rowFamily.size(); ++r) {
        const bool newFamily = r == 0 || rowFamily[r] != rowFamily[r - 1];
        if (newFamily) {
            if (r > 0) {
                g_aut.bands.back().bottom = y + S(4);
                y += S(10);
            }
            const int f = rowFamily[r] == 99 ? 6 : std::min(rowFamily[r], 6);
            g_aut.bands.push_back({rowFamily[r] == 99 ? L"NOT REACHABLE FROM q0" : famTitle[f], y, 0, famFill[f]});
            y += headerH;
        }
        y += rowLoop[r] ? loopR + th + S(4) : S(6);
        rowY[r] = y + hh;
        y += 2 * hh + S(4);
    }
    if (!g_aut.bands.empty()) g_aut.bands.back().bottom = y + S(4);
    g_aut.barBottom = y + S(4);

    double right = 0;
    for (size_t i = 0; i < g_aut.boxes.size(); ++i) {
        AutBox& b = g_aut.boxes[i];
        b.x = colX[b.depth];
        b.y = rowY[b.row];
        right = std::max(right, b.x + std::max(b.hw, loopW[i] / 2));
    }
    right = std::max(right, margin + textW(g_aut.legend1));
    right = std::max(right, margin + textW(g_aut.legend2));
    g_aut.width = static_cast<int>(right + margin);
    g_aut.height = static_cast<int>(g_aut.barBottom + margin);
    g_aut.startId = a->states[a->start].id;
    g_aut.valid = true;

    SelectObject(dc, oldFont);
    ReleaseDC(g_autView, dc);
    updateAutScrollbars();
}

void paintAutomaton(HDC dc, RECT rc) {
    FillRect(dc, &rc, static_cast<HBRUSH>(GetStockObject(WHITE_BRUSH)));
    SetBkMode(dc, TRANSPARENT);
    if (!g_aut.valid) {
        SelectObject(dc, g_uiFont);
        TextOutW(dc, S(10), S(10), L"No automaton selected.", 22);
        return;
    }
    const AutLayout& L = g_aut;
    SetViewportOrgEx(dc, -g_autScrollX, -g_autScrollY, nullptr);
    SelectObject(dc, g_smallFont);
    SIZE tsz{};
    GetTextExtentPoint32W(dc, L"Ag", 2, &tsz);
    const double th = tsz.cy, hh = L.hh;
    auto text = [&](const std::wstring& s, double cx, double cy, COLORREF c) {  // centred
        SIZE sz{};
        GetTextExtentPoint32W(dc, s.c_str(), static_cast<int>(s.size()), &sz);
        SetTextColor(dc, c);
        TextOutW(dc, static_cast<int>(cx - sz.cx / 2.0), static_cast<int>(cy - sz.cy / 2.0), s.c_str(),
                 static_cast<int>(s.size()));
    };
    const COLORREF ink = RGB(55, 60, 80), labelInk = RGB(25, 55, 150), blue = RGB(30, 95, 205);

    // Legend.
    SetTextColor(dc, RGB(60, 60, 70));
    TextOutW(dc, S(14), S(8), L.legend1.c_str(), static_cast<int>(L.legend1.size()));
    SetTextColor(dc, RGB(105, 105, 115));
    TextOutW(dc, S(14), static_cast<int>(S(10) + th), L.legend2.c_str(), static_cast<int>(L.legend2.size()));

    // Family bands with their titles.
    const double barRight = L.barX + L.barW;
    for (const AutBand& b : L.bands) {
        HBRUSH br = CreateSolidBrush(b.fill);
        RECT r = {static_cast<LONG>(barRight - S(2)), static_cast<LONG>(b.top), static_cast<LONG>(L.width - S(8)),
                  static_cast<LONG>(b.bottom)};
        FillRect(dc, &r, br);
        DeleteObject(br);
        SetTextColor(dc, RGB(110, 110, 130));
        TextOutW(dc, static_cast<int>(barRight + S(10)), static_cast<int>(b.top + S(4)), b.title.c_str(),
                 static_cast<int>(b.title.size()));
    }

    HPEN edgePen = CreatePen(PS_SOLID, std::max(1, S(1)), ink);
    HBRUSH edgeBrush = CreateSolidBrush(ink);
    HGDIOBJ oldPen = SelectObject(dc, edgePen);
    HGDIOBJ oldBrush = SelectObject(dc, edgeBrush);
    auto line = [&](double x0, double y0, double x1, double y1) {
        MoveToEx(dc, static_cast<int>(x0), static_cast<int>(y0), nullptr);
        LineTo(dc, static_cast<int>(x1), static_cast<int>(y1));
    };

    // Arrows from q0 into each lane (labels in bold, boxes in the normal font).
    SelectObject(dc, g_boldFont);
    for (const auto& s : L.starts) {
        const AutBox& b = L.boxes[s.first];
        const double x1 = b.x - b.hw - S(1);
        line(barRight, b.y, x1, b.y);
        drawArrowHead(dc, {x1, b.y}, {1, 0});
        text(s.second, barRight + L.startColW / 2, b.y - th / 2 - S(1), labelInk);
    }
    // Arrows inside lanes: straight on the same row, an elbow down to a lower row.
    for (const AutEdge& e : L.edges) {
        const AutBox& u = L.boxes[e.from];
        const AutBox& v = L.boxes[e.to];
        const double x0 = u.x + u.hw, x1 = v.x - v.hw - S(1);
        double labelFrom = x0;
        if (u.row == v.row) {
            line(x0, u.y, x1, v.y);
        } else {
            const double trunk = x0 + S(14);
            line(x0, u.y, trunk, u.y);
            line(trunk, u.y, trunk, v.y);
            line(trunk, v.y, x1, v.y);
            labelFrom = trunk;
        }
        drawArrowHead(dc, {x1, v.y}, {1, 0});
        text(e.label, (labelFrom + x1) / 2, v.y - th / 2 - S(1), labelInk);
    }
    // Self-loops: an arc over the top of the box, its label above.
    SelectObject(dc, GetStockObject(NULL_BRUSH));
    for (const AutBox& b : L.boxes) {
        if (b.loop.empty()) continue;
        const double cx = b.x, top = b.y - hh, rx = S(11), ry = S(9);
        Arc(dc, static_cast<int>(cx - rx), static_cast<int>(top - ry), static_cast<int>(cx + rx),
            static_cast<int>(top + ry), static_cast<int>(cx + rx), static_cast<int>(top),
            static_cast<int>(cx - rx), static_cast<int>(top));
        SelectObject(dc, edgeBrush);
        drawArrowHead(dc, {cx + rx, top}, {0, 1});
        SelectObject(dc, GetStockObject(NULL_BRUSH));
        text(b.loop, cx, top - ry - th / 2 - S(1), labelInk);
    }
    SelectObject(dc, g_smallFont);

    // The start state q0: a tall bar, with "start" coming in from above.
    {
        HPEN p = CreatePen(PS_SOLID, S(2), blue);
        HBRUSH f = CreateSolidBrush(RGB(214, 229, 255));
        SelectObject(dc, p);
        SelectObject(dc, f);
        RoundRect(dc, static_cast<int>(L.barX), static_cast<int>(L.barTop), static_cast<int>(barRight),
                  static_cast<int>(L.barBottom), S(10), S(10));
        HBRUSH bb = CreateSolidBrush(blue);
        SelectObject(dc, bb);
        const double cx = L.barX + L.barW / 2;
        line(cx, L.barTop - S(26), cx, L.barTop - S(1));
        drawArrowHead(dc, {cx, L.barTop - S(1)}, {0, 1});
        SetTextColor(dc, blue);
        TextOutW(dc, static_cast<int>(cx + S(6)), static_cast<int>(L.barTop - S(24)), L"start", 5);
        // "q0 START" written along the bar, repeated so it stays visible while scrolling.
        LOGFONTW lf{};
        GetObjectW(g_boldFont, sizeof lf, &lf);
        lf.lfEscapement = lf.lfOrientation = 900;
        HFONT vf = CreateFontIndirectW(&lf);
        HGDIOBJ of = SelectObject(dc, vf);
        const std::wstring q0 = L"q" + std::to_wstring(L.startId) + L"  START";
        SIZE sz{};
        GetTextExtentPoint32W(dc, q0.c_str(), static_cast<int>(q0.size()), &sz);
        for (double yy = L.barTop + S(16) + sz.cx; yy < L.barBottom - S(8); yy += sz.cx + S(260))
            TextOutW(dc, static_cast<int>(cx - sz.cy / 2.0), static_cast<int>(yy), q0.c_str(),
                     static_cast<int>(q0.size()));
        SelectObject(dc, of);
        DeleteObject(vf);
        SelectObject(dc, edgePen);
        SelectObject(dc, edgeBrush);
        DeleteObject(p);
        DeleteObject(f);
        DeleteObject(bb);
    }

    // States.
    HPEN statePen = CreatePen(PS_SOLID, std::max(1, S(1)) + 1, RGB(45, 50, 65));
    HPEN ghostPen = CreatePen(PS_DOT, 1, RGB(120, 120, 135));
    const int corner = static_cast<int>(hh * 1.2);
    for (const AutBox& b : L.boxes) {
        const DfaState& st = g_store.find(g_selectedId)->states[b.state];
        const int l = static_cast<int>(b.x - b.hw), t = static_cast<int>(b.y - hh);
        const int r = static_cast<int>(b.x + b.hw), btm = static_cast<int>(b.y + hh);
        if (b.ghost) {
            SelectObject(dc, ghostPen);
            SelectObject(dc, GetStockObject(WHITE_BRUSH));
            RoundRect(dc, l, t, r, btm, corner, corner);
            text(b.text, b.x, b.y, RGB(105, 105, 120));
            continue;
        }
        SelectObject(dc, statePen);
        HBRUSH f = CreateSolidBrush(st.accepting ? RGB(212, 242, 214) : RGB(255, 255, 255));
        SelectObject(dc, f);
        RoundRect(dc, l, t, r, btm, corner, corner);
        if (st.accepting) {
            SelectObject(dc, GetStockObject(NULL_BRUSH));
            const int in = S(3);
            RoundRect(dc, l + in, t + in, r - in, btm - in, corner, corner);
        }
        SelectObject(dc, edgeBrush);
        DeleteObject(f);
        text(b.text, b.x, b.y, RGB(15, 20, 30));
    }

    SetViewportOrgEx(dc, 0, 0, nullptr);
    SelectObject(dc, oldPen);
    SelectObject(dc, oldBrush);
    DeleteObject(edgePen);
    DeleteObject(edgeBrush);
    DeleteObject(statePen);
    DeleteObject(ghostPen);
}

LRESULT CALLBACK AutomatonViewProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
        case WM_PAINT: {
            PAINTSTRUCT ps;
            HDC dc = BeginPaint(hwnd, &ps);
            RECT rc;
            GetClientRect(hwnd, &rc);
            // Double buffering to avoid flicker while resizing or scrolling.
            HDC mem = CreateCompatibleDC(dc);
            HBITMAP bmp = CreateCompatibleBitmap(dc, std::max(1L, rc.right), std::max(1L, rc.bottom));
            HGDIOBJ old = SelectObject(mem, bmp);
            paintAutomaton(mem, rc);
            BitBlt(dc, 0, 0, rc.right, rc.bottom, mem, 0, 0, SRCCOPY);
            SelectObject(mem, old);
            DeleteObject(bmp);
            DeleteDC(mem);
            EndPaint(hwnd, &ps);
            return 0;
        }
        case WM_ERASEBKGND:
            return 1;
        case WM_SIZE:
            updateAutScrollbars();
            InvalidateRect(hwnd, nullptr, FALSE);
            return 0;
        case WM_HSCROLL:
        case WM_VSCROLL: {
            const bool horz = msg == WM_HSCROLL;
            SCROLLINFO si{};
            si.cbSize = sizeof si;
            si.fMask = SIF_ALL;
            GetScrollInfo(hwnd, horz ? SB_HORZ : SB_VERT, &si);
            int pos = si.nPos;
            switch (LOWORD(wp)) {
                case SB_LINELEFT: pos -= S(40); break;
                case SB_LINERIGHT: pos += S(40); break;
                case SB_PAGELEFT: pos -= static_cast<int>(si.nPage); break;
                case SB_PAGERIGHT: pos += static_cast<int>(si.nPage); break;
                case SB_THUMBTRACK:
                case SB_THUMBPOSITION: pos = si.nTrackPos; break;
            }
            (horz ? g_autScrollX : g_autScrollY) = pos;
            updateAutScrollbars();
            InvalidateRect(hwnd, nullptr, FALSE);
            return 0;
        }
        case WM_MOUSEWHEEL: {
            const int delta = GET_WHEEL_DELTA_WPARAM(wp);
            const bool shift = (GET_KEYSTATE_WPARAM(wp) & MK_SHIFT) != 0;
            (shift ? g_autScrollX : g_autScrollY) -= delta * S(60) / WHEEL_DELTA;
            updateAutScrollbars();
            InvalidateRect(hwnd, nullptr, FALSE);
            return 0;
        }
        case WM_LBUTTONDOWN:
            SetFocus(hwnd);  // so the mouse wheel scrolls the diagram
            return 0;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

// ------------------------------------------------------------------ layout
void showPage(int page) {
    g_page = page;
    TabCtrl_SetCurSel(g_tabs, page);
    auto vis = [](HWND h, bool on) { ShowWindow(h, on ? SW_SHOW : SW_HIDE); };
    vis(g_cpp, page == PAGE_CPP);
    vis(g_tokens, page == PAGE_TOKENS);
    vis(g_runInLabel, page == PAGE_RUN);
    vis(g_runIn, page == PAGE_RUN);
    vis(g_runOut, page == PAGE_RUN);
    vis(g_btnTreeMode, page == PAGE_TREE);
    vis(g_tree, page == PAGE_TREE && !g_treeDrawing);
    vis(g_btnExpand, page == PAGE_TREE && !g_treeDrawing);
    vis(g_btnCollapse, page == PAGE_TREE && !g_treeDrawing);
    vis(g_treeDraw, page == PAGE_TREE && g_treeDrawing);
    vis(g_chkCompact, page == PAGE_TREE && g_treeDrawing);
    vis(g_symbols, page == PAGE_SYMBOLS);
    vis(g_traceLabel, page == PAGE_SYMBOLS);
    vis(g_trace, page == PAGE_SYMBOLS);
    vis(g_diags, page == PAGE_DIAGS);
    for (HWND h : {g_autList, g_autIdLabel, g_autId, g_autTemplate, g_autInsert, g_autFind,
                   g_autDelete, g_autStatus, g_autDef, g_autView})
        vis(h, page == PAGE_AUTOMATON);
}

void layout() {
    RECT rc;
    GetClientRect(g_main, &rc);
    const int W = rc.right, H = rc.bottom, m = S(8), bh = S(28);
    int x = m;
    auto place = [](HWND h, int x, int y, int w, int hgt) { MoveWindow(h, x, y, w, hgt, TRUE); };
    place(g_btnOpen, x, m, S(80), bh); x += S(86);
    place(g_btnDemo, x, m, S(96), bh); x += S(102);
    place(g_btnTranslate, x, m, S(110), bh); x += S(116);
    place(g_btnRun, x, m, S(90), bh); x += S(96);
    place(g_btnSave, x, m, S(100), bh); x += S(110);
    place(g_status, x, m + S(5), std::max(10, W - x - m), bh);

    const int top = m + bh + m;
    const int leftW = std::max(S(260), static_cast<int>(W * 0.36));
    place(g_srcLabel, m, top, leftW, S(18));
    place(g_source, m, top + S(20), leftW, std::max(10, H - top - S(20) - S(26) - m));
    place(g_caret, m, H - m - S(20), leftW, S(20));

    const int tx = m + leftW + m, tw = std::max(10, W - tx - m), th = std::max(10, H - top - m);
    place(g_tabs, tx, top, tw, th);
    RECT d = {tx, top, tx + tw, top + th};
    TabCtrl_AdjustRect(g_tabs, FALSE, &d);
    const int dx = d.left, dy = d.top, dw = d.right - d.left, dh = d.bottom - d.top;

    place(g_cpp, dx, dy, dw, dh);
    // Run output tab: a small input box on top, the program's output below.
    const int inH = S(70);
    place(g_runInLabel, dx, dy + S(2), dw, S(18));
    place(g_runIn, dx, dy + S(22), dw, inH);
    place(g_runOut, dx, dy + S(28) + inH, dw, std::max(10, dh - S(28) - inH));
    place(g_tokens, dx, dy, dw, dh);
    place(g_diags, dx, dy, dw, dh);
    // Derivation tree tab: [Show as list/drawing] [Compact] or [Expand all][Collapse all]
    place(g_btnTreeMode, dx, dy, S(120), S(26));
    place(g_chkCompact, dx + S(128), dy + S(3), S(300), S(22));
    place(g_btnExpand, dx + S(128), dy, S(100), S(26));
    place(g_btnCollapse, dx + S(234), dy, S(100), S(26));
    place(g_tree, dx, dy + S(30), dw, dh - S(30));
    place(g_treeDraw, dx, dy + S(30), dw, dh - S(30));
    const int symH = dh * 45 / 100;
    place(g_symbols, dx, dy, dw, symH);
    place(g_traceLabel, dx, dy + symH + S(4), dw, S(18));
    place(g_trace, dx, dy + symH + S(24), dw, dh - symH - S(24));

    const int cw = std::min(S(215), dw / 2), g = S(6);
    int y = dy;
    place(g_autList, dx, y, cw, S(96)); y += S(100);
    place(g_autIdLabel, dx, y + S(4), S(28), S(20));
    place(g_autId, dx + S(30), y, S(60), S(24));
    place(g_autTemplate, dx + S(96), y, cw - S(96), S(200)); y += S(30);
    const int bw = (cw - 2 * g) / 3;
    place(g_autInsert, dx, y, bw, S(26));
    place(g_autFind, dx + bw + g, y, bw, S(26));
    place(g_autDelete, dx + 2 * (bw + g), y, bw, S(26)); y += S(30);
    place(g_autStatus, dx, y, cw, S(48)); y += S(52);
    place(g_autDef, dx, y, cw, std::max(10, dy + dh - y));
    place(g_autView, dx + cw + g, dy, std::max(10, dw - cw - g), dh);
}

// ------------------------------------------------------------------ creation
HWND mk(const wchar_t* cls, const wchar_t* text, DWORD style, int id, DWORD ex = 0) {
    HWND h = CreateWindowExW(ex, cls, text, WS_CHILD | WS_VISIBLE | style, 0, 0, 10, 10, g_main,
                             reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)), g_inst, nullptr);
    SendMessageW(h, WM_SETFONT, reinterpret_cast<WPARAM>(g_uiFont), TRUE);
    return h;
}

HWND mkListView(int id) {
    HWND lv = mk(WC_LISTVIEWW, L"", LVS_REPORT | LVS_SHOWSELALWAYS | LVS_SINGLESEL, id, WS_EX_CLIENTEDGE);
    ListView_SetExtendedListViewStyle(lv, LVS_EX_FULLROWSELECT | LVS_EX_GRIDLINES | LVS_EX_DOUBLEBUFFER);
    return lv;
}

void createControls() {
    g_btnOpen = mk(L"BUTTON", L"Open...", BS_PUSHBUTTON, IDC_OPEN);
    g_btnDemo = mk(L"BUTTON", L"Load demo", BS_PUSHBUTTON, IDC_DEMO);
    g_btnTranslate = mk(L"BUTTON", L"Translate (F5)", BS_DEFPUSHBUTTON, IDC_TRANSLATE);
    g_btnRun = mk(L"BUTTON", L"Run (F6)", BS_PUSHBUTTON, IDC_RUN);
    g_btnSave = mk(L"BUTTON", L"Save C++...", BS_PUSHBUTTON, IDC_SAVE);
    g_status = mk(L"STATIC", L"Press Translate (F5) to translate the MiniPy program.",
                  SS_LEFTNOWORDWRAP | SS_ENDELLIPSIS, IDC_STATUS);
    EnableWindow(g_btnSave, FALSE);

    g_srcLabel = mk(L"STATIC", L"MiniPy source", 0, IDC_SRC_LABEL);
    g_source = mk(L"EDIT", L"", ES_MULTILINE | ES_AUTOVSCROLL | ES_AUTOHSCROLL | ES_WANTRETURN |
                                   ES_NOHIDESEL | WS_VSCROLL | WS_HSCROLL | WS_TABSTOP,
                  IDC_SOURCE, WS_EX_CLIENTEDGE);
    SendMessageW(g_source, WM_SETFONT, reinterpret_cast<WPARAM>(g_monoFont), TRUE);
    SendMessageW(g_source, EM_SETLIMITTEXT, 1 << 20, 0);
    SetWindowTextW(g_source, toEditText(demoProgram()).c_str());
    g_caret = mk(L"STATIC", L"", 0, IDC_CARET);

    g_tabs = mk(WC_TABCONTROLW, L"", WS_CLIPSIBLINGS, IDC_TABS);
    const wchar_t* names[PAGE_COUNT] = {L"Generated C++", L"Run output", L"Tokens", L"Derivation tree",
                                        L"Symbol table", L"Diagnostics", L"Automaton"};
    for (int i = 0; i < PAGE_COUNT; ++i) {
        TCITEMW ti{};
        ti.mask = TCIF_TEXT;
        ti.pszText = const_cast<wchar_t*>(names[i]);
        TabCtrl_InsertItem(g_tabs, i, &ti);
    }

    const DWORD roEdit = ES_MULTILINE | ES_READONLY | ES_AUTOVSCROLL | ES_AUTOHSCROLL | WS_VSCROLL | WS_HSCROLL;
    g_cpp = mk(L"EDIT", L"", roEdit, IDC_CPP, WS_EX_CLIENTEDGE);
    SendMessageW(g_cpp, WM_SETFONT, reinterpret_cast<WPARAM>(g_monoFont), TRUE);

    g_runInLabel = mk(L"STATIC", L"Program input for input() calls (one value per line), then press Run (F6):",
                      0, IDC_RUN_IN_LABEL);
    g_runIn = mk(L"EDIT", L"", ES_MULTILINE | ES_AUTOVSCROLL | ES_WANTRETURN | WS_VSCROLL | WS_TABSTOP,
                 IDC_RUN_IN, WS_EX_CLIENTEDGE);
    SendMessageW(g_runIn, WM_SETFONT, reinterpret_cast<WPARAM>(g_monoFont), TRUE);
    g_runOut = mk(L"EDIT", L"", roEdit, IDC_RUN_OUT, WS_EX_CLIENTEDGE);
    SendMessageW(g_runOut, WM_SETFONT, reinterpret_cast<WPARAM>(g_monoFont), TRUE);
    SetWindowTextW(g_runOut, L"Press Run (F6). The generated C++ is compiled with g++ and run, and what "
                             L"it prints appears here.");

    g_tokens = mkListView(IDC_TOKENS);
    lvColumns(g_tokens, {{L"#", 40}, {L"Token type", 110}, {L"Lexeme", 220}, {L"Line", 60}, {L"Column", 70}});

    g_btnExpand = mk(L"BUTTON", L"Expand all", BS_PUSHBUTTON, IDC_EXPAND);
    g_btnCollapse = mk(L"BUTTON", L"Collapse all", BS_PUSHBUTTON, IDC_COLLAPSE);
    g_tree = mk(WC_TREEVIEWW, L"", TVS_HASBUTTONS | TVS_HASLINES | TVS_LINESATROOT | TVS_SHOWSELALWAYS,
                IDC_TREE, WS_EX_CLIENTEDGE);
    SendMessageW(g_tree, WM_SETFONT, reinterpret_cast<WPARAM>(g_monoFont), TRUE);
    g_btnTreeMode = mk(L"BUTTON", L"Show as list", BS_PUSHBUTTON, IDC_TREE_MODE);
    g_chkCompact = mk(L"BUTTON", L"Compact (hide ε and one-child chains)", BS_AUTOCHECKBOX, IDC_TREE_COMPACT);
    SendMessageW(g_chkCompact, BM_SETCHECK, BST_CHECKED, 0);
    g_treeDraw = mk(L"MiniPyTreeDrawing", L"", WS_HSCROLL | WS_VSCROLL, IDC_TREE_DRAW, WS_EX_CLIENTEDGE);

    g_symbols = mkListView(IDC_SYMBOLS);
    lvColumns(g_symbols, {{L"Name", 110}, {L"Type", 60}, {L"First assignment", 140},
                          {L"C++ name", 110}, {L"Assignments", 90}, {L"Uses", 60}});
    g_traceLabel = mk(L"STATIC",
                      L"Attribute evaluation (Chapter 5): how each type attribute was computed",
                      0, IDC_TRACE_LABEL);
    g_trace = mk(L"EDIT", L"", roEdit, IDC_TRACE, WS_EX_CLIENTEDGE);
    SendMessageW(g_trace, WM_SETFONT, reinterpret_cast<WPARAM>(g_monoFont), TRUE);

    g_diags = mkListView(IDC_DIAGS);
    lvColumns(g_diags, {{L"Phase", 80}, {L"Line", 50}, {L"Column", 60}, {L"Message (double-click to jump)", 600}});

    g_autList = mk(L"LISTBOX", L"", LBS_NOTIFY | WS_VSCROLL | LBS_NOINTEGRALHEIGHT, IDC_AUT_LIST, WS_EX_CLIENTEDGE);
    g_autIdLabel = mk(L"STATIC", L"ID:", 0, IDC_AUT_ID_LABEL);
    g_autId = mk(L"EDIT", L"2", ES_NUMBER | ES_AUTOHSCROLL, IDC_AUT_ID, WS_EX_CLIENTEDGE);
    g_autTemplate = mk(L"COMBOBOX", L"", CBS_DROPDOWNLIST | WS_VSCROLL, IDC_AUT_TEMPLATE);
    for (AutomatonTemplate t : {AutomatonTemplate::MiniPyStandard, AutomatonTemplate::MiniPyNoComments,
                                AutomatonTemplate::MiniPyNoStrings}) {
        SendMessageW(g_autTemplate, CB_ADDSTRING, 0,
                     reinterpret_cast<LPARAM>(widen(std::string("Template: ") + templateName(t)).c_str()));
    }
    SendMessageW(g_autTemplate, CB_SETCURSEL, 1, 0);
    g_autInsert = mk(L"BUTTON", L"Insert", BS_PUSHBUTTON, IDC_AUT_INSERT);
    g_autFind = mk(L"BUTTON", L"Find", BS_PUSHBUTTON, IDC_AUT_FIND);
    g_autDelete = mk(L"BUTTON", L"Delete", BS_PUSHBUTTON, IDC_AUT_DELETE);
    g_autStatus = mk(L"STATIC",
                     L"Click an automaton to use it for lexing. Insert copies the chosen template "
                     L"under the ID; Find and Delete search by ID.",
                     0, IDC_AUT_STATUS);
    g_autDef = mk(L"EDIT", L"", roEdit, IDC_AUT_DEF, WS_EX_CLIENTEDGE);
    SendMessageW(g_autDef, WM_SETFONT, reinterpret_cast<WPARAM>(g_smallFont), TRUE);
    g_autView = mk(L"MiniPyAutomatonView", L"", WS_HSCROLL | WS_VSCROLL, IDC_AUT_VIEW, WS_EX_CLIENTEDGE);

    g_store.insert(makeAutomaton(AutomatonTemplate::MiniPyStandard, 1));
    selectAutomaton(1);
    showPage(PAGE_CPP);
}

void createFonts() {
    HDC dc = GetDC(nullptr);
    g_scale = GetDeviceCaps(dc, LOGPIXELSY) / 96.0;
    ReleaseDC(nullptr, dc);
    NONCLIENTMETRICSW ncm{};
    ncm.cbSize = sizeof ncm;
    SystemParametersInfoW(SPI_GETNONCLIENTMETRICS, sizeof ncm, &ncm, 0);
    g_uiFont = CreateFontIndirectW(&ncm.lfMessageFont);
    LOGFONTW lf = ncm.lfMessageFont;
    lf.lfWeight = FW_BOLD;
    g_boldFont = CreateFontIndirectW(&lf);
    lf = ncm.lfMessageFont;
    lf.lfHeight = -S(11);
    g_smallFont = CreateFontIndirectW(&lf);
    g_monoFont = CreateFontW(-S(14), 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
                             OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY,
                             FIXED_PITCH | FF_MODERN, L"Consolas");
}

void updateCaret() {
    DWORD selStart = 0;
    SendMessageW(g_source, EM_GETSEL, reinterpret_cast<WPARAM>(&selStart), 0);
    LRESULT line = SendMessageW(g_source, EM_LINEFROMCHAR, selStart, 0);
    LRESULT lineStart = SendMessageW(g_source, EM_LINEINDEX, line, 0);
    const Automaton* a = g_store.find(g_selectedId);
    std::wstring s = L"Line " + std::to_wstring(line + 1) + L", Column " +
                     std::to_wstring(selStart - lineStart + 1) + L"      Lexer automaton: " +
                     (a ? L"#" + std::to_wstring(a->id) + L" " + widen(a->name) : L"none selected");
    wchar_t cur[256];
    GetWindowTextW(g_caret, cur, 256);
    if (s != cur) SetWindowTextW(g_caret, s.c_str());
}

LRESULT CALLBACK MainProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
        case WM_CREATE:
            g_main = hwnd;
            createControls();
            SetTimer(hwnd, IDT_CARET, 150, nullptr);
            return 0;
        case WM_SIZE:
            layout();
            return 0;
        case WM_GETMINMAXINFO: {
            auto* mmi = reinterpret_cast<MINMAXINFO*>(lp);
            mmi->ptMinTrackSize = {S(900), S(560)};
            return 0;
        }
        case WM_TIMER:
            if (wp == IDT_CARET) updateCaret();
            return 0;
        case WM_CTLCOLORSTATIC: {
            // Read-only edits keep a white background for readability.
            HWND ctl = reinterpret_cast<HWND>(lp);
            if (ctl == g_cpp || ctl == g_trace || ctl == g_autDef) {
                SetBkColor(reinterpret_cast<HDC>(wp), RGB(255, 255, 255));
                return reinterpret_cast<LRESULT>(GetStockObject(WHITE_BRUSH));
            }
            break;
        }
        case WM_NOTIFY: {
            auto* hdr = reinterpret_cast<NMHDR*>(lp);
            if (hdr->idFrom == IDC_TABS && hdr->code == TCN_SELCHANGE) {
                showPage(TabCtrl_GetCurSel(g_tabs));
            } else if (hdr->idFrom == IDC_DIAGS && hdr->code == NM_DBLCLK) {
                int row = reinterpret_cast<NMITEMACTIVATE*>(lp)->iItem;
                if (row >= 0 && row < static_cast<int>(g_last.diagnostics.size()))
                    gotoSource(g_last.diagnostics[row].line, g_last.diagnostics[row].column);
            }
            return 0;
        }
        case WM_COMMAND: {
            const int id = LOWORD(wp), code = HIWORD(wp);
            switch (id) {
                case IDC_TRANSLATE: translate(); break;
                case IDC_RUN: runProgram(); break;
                case IDC_SAVE: saveCpp(); break;
                case IDC_OPEN: openSource(); break;
                case IDC_DEMO:
                    SetWindowTextW(g_source, toEditText(demoProgram()).c_str());
                    setStatus(L"Demo program loaded. Press Translate (F5).");
                    break;
                case IDC_EXPAND: expandAll(g_tree, TreeView_GetRoot(g_tree), TVE_EXPAND); break;
                case IDC_COLLAPSE: expandAll(g_tree, TreeView_GetRoot(g_tree), TVE_COLLAPSE); break;
                case IDC_TREE_MODE:
                    g_treeDrawing = !g_treeDrawing;
                    SetWindowTextW(g_btnTreeMode, g_treeDrawing ? L"Show as list" : L"Show as drawing");
                    showPage(PAGE_TREE);
                    break;
                case IDC_TREE_COMPACT:
                    g_treeCompact = SendMessageW(g_chkCompact, BM_GETCHECK, 0, 0) == BST_CHECKED;
                    rebuildTreeDrawing();
                    break;
                case IDC_AUT_INSERT: onInsert(); break;
                case IDC_AUT_FIND: onFind(); break;
                case IDC_AUT_DELETE: onDelete(); break;
                case IDC_AUT_LIST:
                    if (code == LBN_SELCHANGE) {
                        int idx = static_cast<int>(SendMessageW(g_autList, LB_GETCURSEL, 0, 0));
                        if (idx >= 0) {
                            int aid = static_cast<int>(SendMessageW(g_autList, LB_GETITEMDATA, idx, 0));
                            selectAutomaton(aid);
                            SetWindowTextW(g_autId, std::to_wstring(aid).c_str());
                            autStatus(L"Automaton #" + std::to_wstring(aid) +
                                      L" selected; the lexer now uses its transitions.");
                        }
                    }
                    break;
                case IDC_SOURCE:
                    if (code == EN_CHANGE && (!g_lastCpp.empty() || !g_last.diagnostics.empty()))
                        setStatus(L"Source changed since the last translation. Press Translate (F5).");
                    break;
            }
            return 0;
        }
        case WM_DESTROY:
            PostQuitMessage(0);
            return 0;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

// ------------------------------------------------------------------ self-capture
// `minipy_gui.exe --capture <folder>` translates the demo (and the 'quanity'
// error demo), saves a PNG of every tab, and exits. Used to check the layout
// without driving the desktop.
int pngEncoderClsid(CLSID* clsid) {
    UINT num = 0, size = 0;
    Gdiplus::GetImageEncodersSize(&num, &size);
    if (size == 0) return -1;
    std::vector<BYTE> buf(size);
    auto* info = reinterpret_cast<Gdiplus::ImageCodecInfo*>(buf.data());
    Gdiplus::GetImageEncoders(num, size, info);
    for (UINT i = 0; i < num; ++i) {
        if (wcscmp(info[i].MimeType, L"image/png") == 0) {
            *clsid = info[i].Clsid;
            return static_cast<int>(i);
        }
    }
    return -1;
}

void captureWindow(const std::wstring& path) {
    RECT rc;
    GetWindowRect(g_main, &rc);
    const int w = rc.right - rc.left, h = rc.bottom - rc.top;
    HDC screen = GetDC(nullptr);
    HDC mem = CreateCompatibleDC(screen);
    HBITMAP bmp = CreateCompatibleBitmap(screen, w, h);
    HGDIOBJ old = SelectObject(mem, bmp);
    PrintWindow(g_main, mem, 2 /* PW_RENDERFULLCONTENT */);
    SelectObject(mem, old);
    {
        Gdiplus::Bitmap image(bmp, nullptr);
        CLSID png;
        if (pngEncoderClsid(&png) >= 0) image.Save(path.c_str(), &png, nullptr);
    }
    DeleteObject(bmp);
    DeleteDC(mem);
    ReleaseDC(nullptr, screen);
}

void pumpMessages() {
    MSG m;
    for (int i = 0; i < 20; ++i) {
        while (PeekMessageW(&m, nullptr, 0, 0, PM_REMOVE)) {
            TranslateMessage(&m);
            DispatchMessageW(&m);
        }
        Sleep(15);
    }
}

void runCapture(const std::wstring& dir) {
    const wchar_t* names[PAGE_COUNT] = {L"cpp", L"run", L"tokens", L"tree", L"symbols", L"diagnostics", L"automaton"};
    translate();
    for (int p = 0; p < PAGE_COUNT; ++p) {
        if (p == PAGE_DIAGS) continue;
        showPage(p);
        pumpMessages();
        captureWindow(dir + L"\\" + std::to_wstring(p + 1) + L"_" + names[p] + L".png");
    }
    // Run (F6): the demo, then a program that reads input, then an endless loop.
    runProgram();
    pumpMessages();
    captureWindow(dir + L"\\2_run_demo.png");
    SetWindowTextW(g_source, L"name = input(\"Your name? \")\r\nn = int(input(\"How many? \"))\r\n"
                             L"for i in range(n):\r\n    print(\"hello\", name, i)\r\nprint(n / 4)\r\n");
    SetWindowTextW(g_runIn, L"David\r\n3");
    runProgram();
    pumpMessages();
    captureWindow(dir + L"\\2b_run_input.png");
    SetWindowTextW(g_source, L"x = 0\r\nwhile True:\r\n    x += 1\r\n");
    SetWindowTextW(g_runIn, L"");
    runProgram();
    pumpMessages();
    captureWindow(dir + L"\\2c_run_endless.png");
    SetWindowTextW(g_source, toEditText(demoProgram()).c_str());
    translate();
    // The automaton diagram scrolled to the bottom.
    showPage(PAGE_AUTOMATON);
    g_autScrollY = 1 << 20;
    updateAutScrollbars();
    InvalidateRect(g_autView, nullptr, FALSE);
    pumpMessages();
    captureWindow(dir + L"\\6b_automaton_bottom.png");
    g_autScrollY = 0;
    updateAutScrollbars();
    // The derivation tree as a list, and as a full (not compact) drawing.
    g_treeDrawing = false;
    showPage(PAGE_TREE);
    pumpMessages();
    captureWindow(dir + L"\\3b_tree_list.png");
    g_treeDrawing = true;
    g_treeCompact = false;
    SendMessageW(g_chkCompact, BM_SETCHECK, BST_UNCHECKED, 0);
    rebuildTreeDrawing();
    showPage(PAGE_TREE);
    pumpMessages();
    captureWindow(dir + L"\\3c_tree_full.png");
    g_treeCompact = true;
    SendMessageW(g_chkCompact, BM_SETCHECK, BST_CHECKED, 0);
    rebuildTreeDrawing();
    std::string err = demoProgram();
    err.replace(err.find("price * quantity"), 16, "price * quanity");
    SetWindowTextW(g_source, toEditText(err).c_str());
    translate();
    pumpMessages();
    captureWindow(dir + L"\\5_diagnostics_error_demo.png");
}

}  // namespace

int WINAPI wWinMain(HINSTANCE inst, HINSTANCE, PWSTR, int show) {
    g_inst = inst;
    SetProcessDPIAware();
    // Activate the Common Controls v6 manifest stored as resource ID 2 (see
    // minipy_gui.rc) so buttons, tabs and lists use Windows visual styles.
    ACTCTXW actx{};
    actx.cbSize = sizeof actx;
    actx.dwFlags = ACTCTX_FLAG_HMODULE_VALID | ACTCTX_FLAG_RESOURCE_NAME_VALID;
    actx.hModule = inst;
    actx.lpResourceName = MAKEINTRESOURCEW(2);
    HANDLE hActCtx = CreateActCtxW(&actx);
    ULONG_PTR actCookie = 0;
    if (hActCtx != INVALID_HANDLE_VALUE) ActivateActCtx(hActCtx, &actCookie);

    INITCOMMONCONTROLSEX icc{sizeof icc, ICC_TAB_CLASSES | ICC_LISTVIEW_CLASSES | ICC_TREEVIEW_CLASSES |
                                             ICC_STANDARD_CLASSES};
    InitCommonControlsEx(&icc);
    createFonts();

    WNDCLASSW view{};
    view.lpfnWndProc = AutomatonViewProc;
    view.hInstance = inst;
    view.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    view.lpszClassName = L"MiniPyAutomatonView";
    RegisterClassW(&view);
    WNDCLASSW treeCls{};
    treeCls.lpfnWndProc = TreeViewProc;
    treeCls.hInstance = inst;
    treeCls.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    treeCls.lpszClassName = L"MiniPyTreeDrawing";
    RegisterClassW(&treeCls);

    WNDCLASSW wc{};
    wc.lpfnWndProc = MainProc;
    wc.hInstance = inst;
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    wc.hbrBackground = reinterpret_cast<HBRUSH>(COLOR_BTNFACE + 1);
    wc.hIcon = LoadIconW(nullptr, IDI_APPLICATION);
    wc.lpszClassName = L"MiniPyMainWindow";
    RegisterClassW(&wc);

    HWND hwnd = CreateWindowExW(0, wc.lpszClassName, L"MiniPy to C++ Translator",
                                WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN, CW_USEDEFAULT, CW_USEDEFAULT,
                                S(1280), S(780), nullptr, nullptr, inst, nullptr);
    int argc = 0;
    LPWSTR* argv = CommandLineToArgvW(GetCommandLineW(), &argc);
    if (argc >= 3 && std::wstring(argv[1]) == L"--capture") {
        Gdiplus::GdiplusStartupInput gin;
        ULONG_PTR gtoken = 0;
        Gdiplus::GdiplusStartup(&gtoken, &gin, nullptr);
        // Position the window off-screen so the capture does not disturb the desktop.
        SetWindowPos(hwnd, nullptr, -4000, 0, 0, 0, SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
        ShowWindow(hwnd, SW_SHOWNOACTIVATE);
        UpdateWindow(hwnd);
        runCapture(argv[2]);
        Gdiplus::GdiplusShutdown(gtoken);
        DestroyWindow(hwnd);
        LocalFree(argv);
        return 0;
    }
    LocalFree(argv);
    ShowWindow(hwnd, show);
    UpdateWindow(hwnd);

    ACCEL acc[] = {{FVIRTKEY, VK_F5, IDC_TRANSLATE},
                   {FVIRTKEY, VK_F6, IDC_RUN},
                   {FVIRTKEY | FCONTROL, 'S', IDC_SAVE},
                   {FVIRTKEY | FCONTROL, 'O', IDC_OPEN}};
    HACCEL accel = CreateAcceleratorTableW(acc, 4);

    MSG m;
    while (GetMessageW(&m, nullptr, 0, 0) > 0) {
        if (!TranslateAcceleratorW(hwnd, accel, &m)) {
            TranslateMessage(&m);
            DispatchMessageW(&m);
        }
    }
    DestroyAcceleratorTable(accel);
    return static_cast<int>(m.wParam);
}
