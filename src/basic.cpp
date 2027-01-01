// AmigaBASIC programs as saved by SAVE: tokens to text, the way SAVE "name",A writes them. By TjLaZer 2026.
// The meaning of the tokens was worked out by Stefan Reisner and Tobias Ferber for their ab2ascii; this is new code.
// A file: F5, then lines of { flags, length (all of the line), spaces before it, [line number if flags & 80], tokens, 0 }, a line of length 0,
// and from the next odd position the names of variables and labels, each with its length in front.
#include "formats.h"
#include <string.h>
#include <stdio.h>
#include <stdlib.h>
static const char *const one = "ABS|ASC|ATN|CALL|CDBL|CHR$|CINT|CLOSE|COMMON|COS|CVD|CVI|CVS|DATA|ELSE|EOF|EXP|FIELD|FIX|FN|FOR|GET|GOSUB|GOTO|IF|INKEY$|INPUT|INT|LEFT$|LEN|LET|LINE||LOC|LOF|LOG|LSET|MID$|MKD$|MKI$|MKS$|NEXT|ON|OPEN|PRINT|PUT|READ|REM|RETURN|RIGHT$|RND|RSET|SGN|SIN|SPACE$|SQR|STR$|STRING$|TAN||VAL|WEND|WHILE|WRITE|ELSEIF|CLNG|CVL|MKL$|AREA|";       // 80
static const char *const e3 = "STATIC|USING|TO|THEN|NOT|'|>|=|<|+|-|*|/|^|AND|OR|XOR|EQV|IMP|MOD|\\|";
static const char *const f8 = "CHAIN|CLEAR|CLS|CONT|CSNG|DATE$|DEFINT|DEFSNG|DEFDBL|DEFSTR|DEF|DELETE|DIM|EDIT|END|ERASE|ERL|ERROR|ERR|FILES|FRE|HEX$|INSTR|KILL|LIST|LLIST|LOAD|LPOS|LPRINT|MERGE|NAME|NEW|OCT$|OPTION|PEEK|POKE|POS|RANDOMIZE||RESTORE|RESUME|RUN|SAVE||STOP|SWAP|SYSTEM|TIME|TRON|TROFF|VARPTR|WIDTH|BEEP|CIRCLE||MOUSE|POINT|PRESET|PSET|RESET|TIMER|SUB|EXIT|SOUND||MENU|WINDOW||LOCATE|CSRLIN|LBOUND|UBOUND|SHARED|UCASE$|SCROLL|LIBRARY||||||PAINT|SCREEN|DECLARE|FUNCTION|DEFLNG|SADD|AREAFILL|COLOR|PATTERN|PALETTE|SLEEP|CHDIR|STRIG|STICK|";    // 81
static const char *const f9 = "OFF|BREAK|WAIT|USR|TAB|STEP|SPC|OUTPUT|BASE|AS|APPEND|ALL|";      // f4
static const char *const fa = "WAVE|POKEW|POKEL|PEEKW|PEEKL|SAY|TRANSLATE$|OBJECT.SHAPE|OBJECT.PRIORITY|OBJECT.X|OBJECT.Y|OBJECT.VX|OBJECT.VY|OBJECT.AX|OBJECT.AY|OBJECT.CLIP|OBJECT.PLANES|OBJECT.HIT|OBJECT.ON|OBJECT.OFF|OBJECT.START|OBJECT.STOP|OBJECT.CLOSE|COLLISION|";   // 80
static std::string word(const char *l, int n) { while (*l && n > 0) if (*l++ == '|') n--; const char *e = strchr(l, '|'); return n < 0 || !*l || !e ? "" : std::string(l, e); }
bool isBasic(const Bytes &d) {                           // also of the beginning of one
    if (d.size() < 5 || d[0] != 0xf5) return false; size_t i = 1; int n = 0; while (i + 1 < d.size()) { int l = d[i + 1]; if (!l) return n > 0; if (l < 4 || (d[i] & 0x7f)) return false; if (i + l > d.size()) return n > 0; if (d[i + l - 1] && d[i + l - 2]) return false; i += l; n++; } return n > 0;
}
static std::string real(double v, bool dbl) {            // .5  1.5  100000!  1E+20  .1#  1D+20
    char b[40]; snprintf(b, sizeof b, dbl ? "%.16g" : "%.7g", v); if (dbl && strtod(b, 0) == v) for (int k = 1; k < 16; k++) { char c[40]; snprintf(c, sizeof c, "%.*g", k, v); if (strtod(c, 0) == v) { strcpy(b, c); break; } } std::string s = b; if (!s.compare(0, 2, "0.")) s.erase(0, 1); size_t e = s.find('e'); if (e != std::string::npos) { s[e] = dbl ? 'D' : 'E'; return s; } if (dbl) return s + "#"; return s.find('.') == std::string::npos ? s + "!" : s;
}
bool basicText(const Bytes &d, std::string &o) {
    o.clear(); if (!isBasic(d)) return false; std::vector<std::pair<size_t, int> > names; size_t i = 1, z = d.size(); while (i + 1 < z && d[i + 1]) i += d[i + 1]; bool whole = i + 1 < z; i += 2; if (!(i & 1)) i++; while (whole && i < z) { int l = d[i]; if (i + 1 + l > z) break; names.push_back(std::make_pair(i + 1, l)); i += l + 1; }
    char t[40]; o.reserve(z * 2); size_t at = 1; while (at + 1 < z && d[at + 1]) {
        size_t p = at + 2, e = std::min(z, at + d[at + 1]); bool num = d[at] & 0x80; at += d[at + 1]; auto byte = [&]() { return p < e ? d[p++] : 0; }; auto two = [&]() { int a = byte(); return a << 8 | byte(); }; auto name = [&](int n) { if (n < (int)names.size()) o.append((const char *)&d[0] + names[n].first, names[n].second); else { snprintf(t, sizeof t, "name%d", n); o += t; } };
        if (p < e) o.append(d[p] < 250 ? d[p] : 0, ' '); p++; if (num) { snprintf(t, sizeof t, "%d ", two()); o += t; }
        while (p < e && d[p]) { int c = d[p++]; std::string w; switch (c) {
            case 1: case 2: name(two()); break; case 3: byte(); name(two()); break; case 8: byte(); two(); break;        // 8: where to go on if the condition is false
            case 0x0b: snprintf(t, sizeof t, "&O%o", two()); o += t; break; case 0x0c: snprintf(t, sizeof t, "&H%X", two()); o += t; break; case 0x0e: byte(); snprintf(t, sizeof t, "%d", two()); o += t; break; case 0x0f: snprintf(t, sizeof t, "%d", byte()); o += t; break; case 0x1c: snprintf(t, sizeof t, "%d", (int)(short)two()); o += t; break;
            case 0x1d: { u32 v = (u32)two() << 16; v |= two(); float f; memcpy(&f, &v, 4); o += real(f, false); break; } case 0x1e: { u32 v = (u32)two() << 16; v |= two(); snprintf(t, sizeof t, "%ld&", (long)(int)v); o += t; break; }
            case 0x1f: { unsigned long long v = 0; for (int k = 0; k < 4; k++) v = v << 16 | (unsigned)two(); double f; memcpy(&f, &v, 8); o += real(f, true); break; }
            case '"': o += '"'; while (p < e && d[p]) { o += (char)d[p]; if (d[p++] == '"') break; } break;
            case ':': if (p < e && (d[p] == 0x8e || (d[p] == 0xaf && p + 1 < e && d[p + 1] == 0xe8))) break; o += ':'; break;       // it only separates ELSE and ' inside the file
            case 0xaf: if (p < e && d[p] == 0xe8) { o += '\''; p++; } else o += "REM"; while (p < e && d[p]) o += (char)d[p++]; break;
            case 0xbe: o += "WHILE"; if (p < e && d[p] == 0xec) p++; break; case 0xf8: c = byte(); w = word(f8, c - 0x81); goto put; case 0xf9: c = byte(); w = word(f9, c - 0xf4); goto put; case 0xfa: c = byte(); w = word(fa, c - 0x80); goto put; case 0xfb: c = byte(); if (c == 0xff) w = "PTAB"; goto put;
            default: if (c >= 0x11 && c <= 0x1a) { o += (char)('0' + c - 0x11); break; } if (c == 9 || (c >= 32 && c < 127)) { o += (char)c; break; } w = word(c >= 0xe3 ? e3 : one, c >= 0xe3 ? c - 0xe3 : c - 0x80); put: if (w.empty() && c != 0xd1) { snprintf(t, sizeof t, "<?%02X>", c); w = t; } o += w; } }
        o += '\n'; }
    return true;
}
// Text from anywhere, as a program that AmigaBASIC can load: its own line ends, plain quotes, letters of the Amiga
Bytes basicFile(const std::string &s, int &tooLong) {
    Bytes o; o.reserve(s.size() + 1); size_t i = 0, z = s.size(), line = 0; tooLong = 0; if (z > 2 && !s.compare(0, 3, "\xef\xbb\xbf")) i = 3; bool utf = false, bad = false; for (size_t k = i; k < z; k++) { u8 c = s[k]; if (c < 128) continue; int n = c >= 0xf0 ? 3 : c >= 0xe0 ? 2 : c >= 0xc2 ? 1 : 0; if (!n) bad = true; for (; n; n--) if (++k >= z || ((u8)s[k] & 0xc0) != 0x80) { bad = true; break; } utf = true; } utf = utf && !bad;
    for (; i < z; i++) { u32 c = (u8)s[i]; if (utf && c >= 0xc0) { int n = c >= 0xf0 ? 3 : c >= 0xe0 ? 2 : 1; c &= 0x3f >> n; while (n--) c = c << 6 | ((u8)s[++i] & 0x3f); }
        if (c == 13) { if (i + 1 < z && s[i + 1] == 10) continue; c = 10; } if (c == 0x201c || c == 0x201d || c == 0x93 || c == 0x94) c = '"'; else if (c == 0x2018 || c == 0x2019 || c == 0x91 || c == 0x92) c = '\''; else if (c == 0x2013 || c == 0x2014 || c == 0x2212 || c == 0x96 || c == 0x97) c = '-'; else if (c == 0xa0 || c == 9) c = ' '; else if (c == 0x200b || c == 0xfeff || (c < 32 && c != 10) || (c > 126 && c < 160)) continue; else if (c > 255) c = '?';
        if (c == 10) { while (!o.empty() && o.back() == ' ') { o.pop_back(); line--; } if (line > 250) tooLong++; line = 0; if (o.empty()) continue; } else line++; o.push_back((u8)c); }
    while (!o.empty() && (o.back() == ' ' || o.back() == 10)) o.pop_back(); if (line > 250) tooLong++; if (!o.empty()) o.push_back(10); return o;
}
