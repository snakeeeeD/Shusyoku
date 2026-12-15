#pragma once
#include <string>
#include <vector>
#include <utility>
#include <fstream>
#include <sstream>
#include <ctime>
#include <cstdio>
#include <cstdlib>
#include <random>
#include "TextConv.h"   // ToUtf8・ToWString

// テレメトリ値（int/double/bool/文字列を1つに包む）
struct TVal {
    enum Type { Int, Dbl, Bool, Str } type;
    long long i = 0; double d = 0; bool b = false; std::string s;
    TVal(int v) : type(Int), i(v) {}
    TVal(long long v) : type(Int), i(v) {}
    TVal(unsigned v) : type(Int), i((long long)v) {}
    TVal(double v) : type(Dbl), d(v) {}
    TVal(float v) : type(Dbl), d((double)v) {}
    TVal(bool v) : type(Bool), b(v) {}
    TVal(const char* v) : type(Str), s(v ? v : "") {}
    TVal(const std::string& v) : type(Str), s(v) {}
    TVal(const std::wstring& v) : type(Str), s(ToUtf8(v)) {}

};
using TFields = std::vector<std::pair<std::string, TVal>>;

// ゲーム内データ収集ロガー。JSONL＋人間可読テキストを logs/ に同時出力
//   OS ごとに違う所（ファイルの場所・時刻・送信）は Telemetry.cpp。送信は Windows だけ（WinHTTP）、ブラウザ版はまだ送らない
class Telemetry {
#ifdef _DEBUG
    static constexpr bool WRITE_FILES = true;    // 開発中だけ、手元にもログ（exe の隣の logs/）を書く
#else
    static constexpr bool WRITE_FILES = false;   // 配る版は書かない（exe の隣に logs を作らない）。送信はする
#endif
public:
    static Telemetry& Instance() { static Telemetry t; return t; }

    void Init(const std::string& build) {
        m_build = build;

        std::string ts = TimeStamp("%Y%m%d_%H%M%S");
        char suf[8]; std::snprintf(suf, sizeof(suf), "_%04X", (unsigned)(std::random_device{}() & 0xFFFF));   // ゲームの乱数（rand）は使わない
        m_sessionId = ts + suf;                       // 例 20260828_010203_9F3A

        if (WRITE_FILES) OpenFiles();
        m_open = true;   // ファイルを書かなくても、送信用にはためる
        Log("session_start", { {"build", build} });
    }

    void Shutdown() {
        if (!m_open) return;
        Log("session_end", {});
        Upload();              // = Upload(false) 同期。閉じる前に確実に送り切る
        m_jsonl.close(); m_txt.close();
        m_open = false;
    }

    // 自動付与されるコンテキスト（各Logに毎回くっつく）
    void SetRun(int runId) { m_runId = runId; }
    void SetLocation(int layer, int floor) { m_layer = layer; m_floor = floor; }
    void SetScene(const std::string& s) { m_scene = s; }

    void BeginRun() 
    { 
        m_runId++; m_runStart = std::time(nullptr); }
    long long RunSeconds() const {
        return m_runStart ? (long long)(std::time(nullptr) - m_runStart) : 0;
    }

    void Log(const std::string& event, const TFields& fields = {}) {
        if (!m_open) return;
        std::string clock = TimeStamp("%H:%M:%S");

        // JSONL
        std::ostringstream j;
        j << "{\"t\":\"" << clock << "\""
            << ",\"session\":\"" << m_sessionId << "\""
            << ",\"event\":\"" << Esc(event) << "\""
            << ",\"run\":" << m_runId
            << ",\"layer\":" << m_layer << ",\"floor\":" << m_floor
            << ",\"scene\":\"" << Esc(m_scene) << "\"";
        for (auto& [k, v] : fields) j << ",\"" << Esc(k) << "\":" << JsonVal(v);
        j << "}";
        if (m_jsonl.is_open()) { m_jsonl << j.str() << "\n"; m_jsonl.flush(); }
        m_payload += j.str(); m_payload += "\n";       // ← 送信用バッファ

        // 人間可読
        std::ostringstream h;
        h << "[" << clock << "] L" << m_layer << "-" << m_floor
            << " " << m_scene << " | " << event;
        for (auto& [k, v] : fields) h << "  " << k << "=" << PlainVal(v);
        if (m_txt.is_open()) { m_txt << h.str() << "\n"; m_txt.flush(); }
    }

    // async=true: 裏スレッドで送信（ゲームを止めない）／false: 同期（終了時に使う）
    void Upload(bool async = false);   // Telemetry.cpp

private:
    void OpenFiles();                                 // Telemetry.cpp：exe の隣の logs/ を開く
    static std::string TimeStamp(const char* fmt);    // Telemetry.cpp：今の時刻（その土地の時刻）
    static void PostBody(std::string body);           // Telemetry.cpp：送る（Windows は WinHTTP）
    static std::string Esc(const std::string& s) {
        std::string o; o.reserve(s.size());
        for (char c : s) {
            if (c == '"' || c == '\\') { o += '\\'; o += c; }
            else if (c == '\n') o += "\\n";
            else if (c == '\t') o += "\\t";
            else o += c;
        }
        return o;
    }
    static std::string JsonVal(const TVal& v) {
        switch (v.type) {
        case TVal::Int:  return std::to_string(v.i);
        case TVal::Dbl: { std::ostringstream o; o << v.d; return o.str(); }
        case TVal::Bool: return v.b ? "true" : "false";
        default:         return "\"" + Esc(v.s) + "\"";
        }
    }
    static std::string PlainVal(const TVal& v) {
        switch (v.type) {
        case TVal::Int:  return std::to_string(v.i);
        case TVal::Dbl: { std::ostringstream o; o << v.d; return o.str(); }
        case TVal::Bool: return v.b ? "true" : "false";
        default:         return v.s;
        }
    }


    bool m_open = false;
    std::ofstream m_jsonl, m_txt;
    std::string m_sessionId, m_build, m_scene;
    int m_runId = 0, m_layer = 0, m_floor = 0;

    std::string m_payload;      // 送信用にJSONL全文を保持
#ifdef SUBMIT_BUILD
    bool m_upload = false;      // 提出用ビルド：審査する人のPCからは送らない
#else
    bool m_upload = true;       // 自分のPCで送りたくない時は false に
#endif

    std::time_t m_runStart = 0;
};