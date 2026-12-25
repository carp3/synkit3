// SPDX-License-Identifier: MIT - checks on the unit: <iostream>, <sstream>, <fstream>, <iomanip>, <locale>, <regex>, <filesystem>, <random>
#include <algorithm>
#include <atomic>
#include <chrono>
#include <codecvt>
#include <complex>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <iterator>
#include <limits>
#include <locale>
#include <random>
#include <regex>
#include <set>
#include <sstream>
#include <thread>
#include <vector>
#include <string.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>
using namespace std; namespace fs = std::filesystem;

static int good, bad;
#define OK(...) do { if (__VA_ARGS__) good++; else { bad++; printf("FAIL line %d: %s\n", __LINE__, #__VA_ARGS__); } } while (0)
template <class E, class F> static bool throws(F f) { try { f(); } catch (const E &e) { return e.what()[0] != 0; } catch (...) {} return false; }
template <class... A> static string say(const A &...a) { ostringstream o; (o << ... << a); return o.str(); }
template <class T> static T read(const string &s) { istringstream i(s); T v{}; i >> v; return i.fail() ? T(-99) : v; }

static void numbers() {
    OK(say(1, ' ', -2, ' ', 3u, ' ', -5000000000ll, ' ', 18446744073709551615ull) == "1 -2 3 -5000000000 18446744073709551615"); OK(say(1.5, ' ', 0.1f, ' ', 1e100, ' ', -0.0, ' ', 3.0L) == "1.5 0.1 1e+100 -0 3");
    OK(say(hex, 255, ' ', showbase, 255, ' ', oct, 8, ' ', dec, uppercase, hex, 0xabc) == "ff 0xff 010 0XABC"); OK(say(boolalpha, true, false, noboolalpha, true) == "truefalse1");
    OK(say(setw(6), 42, '|', left, setw(6), 42, '|', internal, setfill('0'), setw(6), -42) == "    42|42    |-00042"); OK(say(fixed, setprecision(3), 3.14159, ' ', scientific, 31415.9, ' ', defaultfloat, setprecision(10), 1.0 / 3) == "3.142 3.142e+04 0.3333333333");
    OK(say(numeric_limits<double>::infinity()) == "inf" && say(numeric_limits<double>::quiet_NaN()) == "nan" && say(showpos, 5) == "+5" && say((void *)0x1234) == "0x1234" && say(complex<double>(1, 2)) == "(1,2)");
    OK(read<int>("42") == 42 && read<int>("-7x") == -7 && read<int>("x") == -99 && read<long long>("-5000000000") == -5000000000ll && read<double>("2.5e3") == 2500 && read<unsigned>("77") == 77 && read<float>(" 1.25") == 1.25f);
    istringstream big("99999999999"); int v = 0; big >> v; OK(big.fail() && v == 2147483647); istringstream h("ff 010 true"); int a, b; bool c; h >> hex >> a >> oct >> b >> boolalpha >> c; OK(a == 255 && b == 8 && c);
    double worst = 0; mt19937 r(1); for (int i = 0; i < 2000; i++) { double x = ldexp((double)r(), (int)(r() % 200) - 100); stringstream s; s << setprecision(17) << x; double y = 0; s >> y; worst = max(worst, abs(y - x) / x); } OK(worst < 1e-15); if (worst) printf("numbers there and back: largest relative error %g\n", worst);
}
static void text() {
    stringstream s("one two  three\nline two\n\nlast"); string a, b, l; s >> a >> b; getline(s, l); OK(a == "one" && b == "two" && l == "  three"); getline(s, l); OK(l == "line two"); getline(s, l); OK(l.empty()); getline(s, l); OK(l == "last" && s.eof() && !getline(s, l));
    istringstream i("a,b,,c"); vector<string> v; while (getline(i, l, ',')) v.push_back(l); OK(v.size() == 4 && v[2].empty() && v[3] == "c"); istringstream w("x y z"); OK(distance(istream_iterator<string>(w), {}) == 3);
    ostringstream o; copy(v.begin(), v.end(), ostream_iterator<string>(o, ";")); OK(o.str() == "a;b;;c;"); o.str(""); o << quoted("say \"hi\""); string q; istringstream(o.str()) >> quoted(q); OK(q == "say \"hi\"");
    char room[8]; istringstream t("abcdefghijk"); t.get(room, 4); OK(!strcmp(room, "abc") && t.peek() == 'd' && t.ignore(2) && t.get() == 'f'); t.seekg(1); OK(t.get() == 'b' && t.tellg() == streampos(2)); t.unget(); OK(t.get() == 'b'); t.read(room, 3); OK(t.gcount() == 3 && !memcmp(room, "cde", 3));
    istringstream e("x"); e.exceptions(ios::failbit); OK(throws<ios_base::failure>([&] { int n; e >> n; })); struct P { int x, y; }; P p{1, 2}; auto print = [](ostream &o, const P &p) -> ostream & { return o << p.x << '/' << p.y; }; ostringstream po; print(po, p); OK(po.str() == "1/2");
    tm d{}; istringstream("2026-12-25 20:15:03") >> get_time(&d, "%Y-%m-%d %H:%M:%S"); OK(d.tm_year == 126 && d.tm_mon == 11 && d.tm_mday == 25 && d.tm_hour == 20 && d.tm_sec == 3); d.tm_wday = 5; OK(say(put_time(&d, "%d.%m.%Y %a %b")) == "25.12.2026 Fri Dec");
}
static void files(const fs::path &dir) {
    fs::path p = dir / "a.txt"; { ofstream o(p); OK(o.is_open()); o << "line 1\n" << 42 << ' ' << 2.5 << '\n'; for (int i = 0; i < 20000; i++) o << i << '\n'; OK(o.good()); }
    { ifstream i(p); string l; int n; double d; getline(i, l); i >> n >> d; OK(l == "line 1" && n == 42 && d == 2.5); long long sum = 0; int x, k = 0; while (i >> x) { sum += x; k++; } OK(k == 20000 && sum == 199990000 && i.eof()); }
    { ofstream o(p, ios::app); o << "end"; } { ifstream i(p, ios::ate); auto size = i.tellg(); OK(size == streampos(fs::file_size(p))); i.seekg(-3, ios::end); string l; i >> l; OK(l == "end"); i.clear(); i.seekg(7); int n; i >> n; OK(n == 42); }
    { fstream f(dir / "b.bin", ios::in | ios::out | ios::binary | ios::trunc); char b[256]; for (int i = 0; i < 256; i++) b[i] = i; f.write(b, 256); f.seekp(10); f.put('!'); f.seekg(9); char c[3]; f.read(c, 3); OK(c[0] == 9 && c[1] == '!' && c[2] == 11); } OK(fs::file_size(dir / "b.bin") == 256);
    ifstream none(dir / "none"); OK(!none && !none.is_open()); ofstream full(dir); OK(!full.is_open()); { ifstream i(p); stringstream all; all << i.rdbuf(); OK(all.str().size() == fs::file_size(p)); }
    { wofstream o(dir / "w.txt"); o << L"gr\u00fc\u00df \u20ac \U0001F697\n" << 7; } { ifstream i(dir / "w.txt"); string l; getline(i, l); OK(l == "gr\xc3\xbc\xc3\x9f \xe2\x82\xac \xf0\x9f\x9a\x97"); } { wifstream i(dir / "w.txt"); wstring l; int n = 0; getline(i, l); i >> n; OK(l == L"gr\u00fc\u00df \u20ac \U0001F697" && n == 7); }
    { ofstream o(dir / "bad.txt"); o << "ok\xff\xfe"; } { wifstream i(dir / "bad.txt"); wstring l; getline(i, l); OK(l.substr(0, 2) == L"ok" && l.size() <= 2); }
}
static void console() {                                     // cin, cout and cerr, seen from outside
    int in[2], out[2]; pipe(in); pipe(out); cout.flush(); fflush(stdout); pid_t c = fork();
    if (!c) { dup2(in[0], 0); dup2(out[1], 1); dup2(out[1], 2); close(in[1]); close(out[0]); int n; string w, l; cin >> n >> w; cin.ignore(); getline(cin, l); cout << n + 1 << w << '[' << l << ']' << endl; cerr << "E" << flush; printf("P"); cout << "C"; wcout << L"\u00e4"; cout << "no newline"; exit(cin.get() == EOF && cin.eof() ? 5 : 6); }
    close(in[0]); close(out[1]); write(in[1], "41 abc\nrest of line\n", 20); close(in[1]); string got; char b[200]; int k; while ((k = ::read(out[0], b, 200)) > 0) got.append(b, k); close(out[0]); int st = 0; waitpid(c, &st, 0);
    OK(got.find("42abc[rest of line]\n") == 0 && got.find('E') != string::npos && got.find("PC") != string::npos && got.find("\xc3\xa4no newline") != string::npos); OK(WIFEXITED(st) && WEXITSTATUS(st) == 5); if (bad) printf("got: %s\n", got.c_str());
}
struct Comma : numpunct<char> { char do_thousands_sep() const override { return '.'; } string do_grouping() const override { return "\3"; } char do_decimal_point() const override { return ','; } };
static void locales() {
    OK(locale().name() == "C" && locale("") != locale("C.UTF-8") && locale("C.UTF-8").name() == "C.UTF-8" && locale::classic() == locale()); OK(throws<runtime_error>([] { locale l("de_DE"); }));
    ostringstream o; o.imbue(locale(locale(), new Comma)); o << 1234567 << ' ' << fixed << setprecision(2) << 1234.5; OK(o.str() == "1.234.567 1.234,50"); istringstream i("1.234,5"); i.imbue(o.getloc()); double d; i >> d; OK(d == 1234.5);
    OK(isalpha('a', locale()) && !isalpha('1', locale()) && toupper('b', locale()) == 'B' && isspace(L' ', locale()) && tolower(L'Q', locale()) == L'q'); auto &c = use_facet<ctype<char>>(locale()); char u[] = "hello 1"; c.toupper(u, u + 7); OK(!strcmp(u, "HELLO 1") && c.is(ctype_base::digit, '7') && !c.is(ctype_base::digit, 'x') && c.is(ctype_base::punct, '!') && c.is(ctype_base::xdigit, 'F'));
    int right = 0; for (int k = 0; k < 128; k++) right += c.is(ctype_base::alpha, k) == !!isalpha(k) && c.is(ctype_base::space, k) == !!isspace(k) && c.is(ctype_base::upper, k) == !!isupper(k) && c.is(ctype_base::print, k) == !!isprint(k) && c.is(ctype_base::cntrl, k) == !!iscntrl(k); OK(right == 128);
    OK(use_facet<collate<char>>(locale()).compare("a", "a" + 1, "b", "b" + 1) < 0 && use_facet<numpunct<char>>(locale()).truename() == "true" && locale()(string("a"), string("b"))); ostringstream m; m << put_money("1234"); OK(m.str() == "1234"); auto &mp = use_facet<moneypunct<char>>(locale()); OK(mp.frac_digits() == 0 && mp.curr_symbol().empty());
    wstring_convert<codecvt_utf8<wchar_t>> conv; OK(conv.to_bytes(L"\u20ac") == "\xe2\x82\xac" && conv.from_bytes("\xc3\xa4") == L"\u00e4"); OK(to_wstring(-42) == L"-42" && stoi(L"77") == 77 && stod(L"2.5") == 2.5); wostringstream w; w << 12 << L"x" << 1.5; OK(w.str() == L"12x1.5");
}
static void expressions() {
    smatch m; string s = "speed=88.5 km/h; rpm=3100"; OK(regex_search(s, m, regex(R"((\w+)=(\d+\.\d+))")) && m[1] == "speed" && m[2] == "88.5" && m.suffix() == " km/h; rpm=3100"); OK(regex_replace(s, regex("[0-9]+"), "#") == "speed=#.# km/h; rpm=#");
    OK(regex_match("2026-12-25", regex(R"(\d{4}-\d\d-\d\d)")) && !regex_match("x2026", regex("\\d+")) && regex_match("HELLO", regex("hello", regex::icase)) && regex_match("a_1", regex("[[:alnum:]_]+"))); regex word("[a-z]+"); OK(distance(sregex_iterator(s.begin(), s.end(), word), {}) == 4);
    OK(regex_match("abab", regex("(ab)\\1")) && regex_match("foobar", regex("foo(?=bar).*")) && regex_match("aXb", regex("a[^a-z]b")) && regex_match("x+y", regex("x\\+y", regex::extended))); OK(throws<regex_error>([] { regex r("(a"); })); OK(regex_search(L"\u00e4 12", wregex(L"\\d+")));
}
static void folders(const fs::path &dir) {
    fs::path p = "/a/b/c.tar.gz"; OK(p.filename() == "c.tar.gz" && p.extension() == ".gz" && p.stem() == "c.tar" && p.parent_path() == "/a/b" && (p / "../d").lexically_normal() == "/a/b/d" && fs::path("/a/b").lexically_relative("/a/c") == "../b" && distance(p.begin(), p.end()) == 4);
    OK(fs::create_directories(dir / "x/y/z") && !fs::create_directories(dir / "x/y/z") && fs::is_directory(dir / "x/y") && !fs::exists(dir / "q")); for (auto n : {"1", "2", "3"}) ofstream(dir / "x" / n) << n;
    set<string> seen; for (auto &e : fs::directory_iterator(dir / "x")) seen.insert(e.path().filename().string() + (e.is_directory() ? "/" : "")); OK(seen == set<string>{"1", "2", "3", "y/"}); int all = 0; for (auto &e : fs::recursive_directory_iterator(dir / "x")) { (void)e; all++; } OK(all == 5);
    fs::copy_file(dir / "x/1", dir / "x/4"); ifstream f(dir / "x/4"); OK(f.get() == '1'); error_code e; OK(!fs::copy_file(dir / "x/1", dir / "x/4", e) && e == errc::file_exists); OK(fs::copy_file(dir / "x/2", dir / "x/4", fs::copy_options::overwrite_existing)); fs::rename(dir / "x/4", dir / "x/5"); OK(!fs::exists(dir / "x/4") && fs::file_size(dir / "x/5") == 1);
    fs::copy(dir / "x", dir / "copy", fs::copy_options::recursive); OK(fs::exists(dir / "copy/y/z") && fs::exists(dir / "copy/5")); fs::resize_file(dir / "x/5", 100); OK(fs::file_size(dir / "x/5") == 100);
    fs::permissions(dir / "x/5", fs::perms::owner_read); OK(fs::status(dir / "x/5").permissions() == fs::perms::owner_read); fs::permissions(dir / "x/5", fs::perms::owner_write, fs::perm_options::add); OK((fs::status(dir / "x/5").permissions() & fs::perms::owner_write) != fs::perms::none);
    auto t = fs::file_time_type::clock::now() - 1h; fs::last_write_time(dir / "x/5", t); auto off = fs::last_write_time(dir / "x/5") - t; OK(off < 2s && off > -2s); auto age = fs::file_time_type::clock::now() - fs::last_write_time(dir / "x/1"); OK(age < 60s && age > -3s);
    auto sp = fs::space("/fs/mp"); OK(sp.capacity > 1000000 && sp.free <= sp.capacity && sp.available <= sp.capacity); auto old = fs::current_path(); fs::current_path(dir); OK(fs::exists("x/1") && fs::absolute("x") == fs::current_path() / "x" && fs::canonical("x/../x/1") == fs::current_path() / "x/1" && fs::equivalent("x/1", dir / "x/1")); fs::current_path(old);
    e.clear(); fs::create_symlink(dir / "x", dir / "link", e); if (e) printf("no symbolic links here: %s\n", e.message().c_str()); else { OK(fs::is_symlink(dir / "link") && fs::read_symlink(dir / "link") == dir / "x" && fs::remove(dir / "link") && fs::exists(dir / "x/1")); }
    OK(throws<fs::filesystem_error>([&] { fs::file_size(dir / "none"); })); try { fs::directory_iterator i(dir / "none"); OK(false); } catch (const fs::filesystem_error &x) { OK(x.path1() == dir / "none" && x.code() == errc::no_such_file_or_directory); } OK(fs::remove_all(dir / "copy") == 7 && !fs::exists(dir / "copy") && fs::remove_all(dir / "none") == 0 && !fs::remove(dir / "none")); OK(fs::is_character_file("/dev/null") && fs::temp_directory_path() != "" );
}
static void rest() {
    random_device d; set<unsigned> s; for (int i = 0; i < 20; i++) s.insert(d()); OK(s.size() > 15); mt19937 r(5489u); r.discard(9999); OK(r() == 4123659995u); normal_distribution<double> n(10, 2); double sum = 0; for (int i = 0; i < 5000; i++) sum += n(r); OK(abs(sum / 5000 - 10) < 0.2);
    vector<thread> v; atomic<int> right{0}; for (int i = 0; i < 4; i++) v.emplace_back([&, i] { for (int k = 0; k < 300; k++) { ostringstream o; o << i << ':' << k << ' ' << k * 0.5; istringstream in(o.str()); int a, b; char c; double x; in >> a >> c >> b >> x; if (a == i && b == k && x == k * 0.5) right++; } }); for (auto &t : v) t.join(); OK(right == 1200);
}
static struct Early { Early() { cout << "before main\n"; } } early;
#define PART(...) do { int g = good, b = bad; try { __VA_ARGS__; } catch (const exception &e) { bad++; printf("FAIL unexpected in %s: %s\n", #__VA_ARGS__, e.what()); } cout << left << setw(16) << #__VA_ARGS__ << good - g << " right, " << bad - b << " wrong" << endl; } while (0)
int main() {
    PART(console()); fs::path dir = "/fs/tmpfs/synkit-streams"; error_code e; fs::remove_all(dir, e); fs::create_directory(dir);
    PART(numbers()); PART(text()); PART(files(dir)); PART(locales()); PART(expressions()); PART(folders(dir)); PART(rest());
    fs::remove_all(dir, e); cout << (bad ? "FAILED " : "PASS ") << (bad ? bad : good) << endl; return bad != 0;
}
