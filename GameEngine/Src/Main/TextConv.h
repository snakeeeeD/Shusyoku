#pragma once
// UTF-8 ⇔ ワイド文字（std::wstring）の変換（Windows の MultiByteToWideChar / WideCharToMultiByte の代わり）
//   wchar_t の大きさは、Windows で 2バイト（UTF-16）、ブラウザ版（Emscripten）で 4バイト（UTF-32）。どちらでも同じ文字になる
//   壊れたバイト列は U+FFFD（?の印）にする（Windows の関数と同じ）
#include <string>

// UTF-8 → ワイド文字
inline std::wstring ToWString(const std::string& s)
{
    std::wstring out;
    out.reserve(s.size());
    const size_t size = s.size();
    for (size_t i = 0; i < size;)
    {
        const unsigned char c = (unsigned char)s[i];
        if (c < 0x80) { out += (wchar_t)c; i++; continue; }

        // 先頭のバイトで、長さと「2バイト目に来てよい範囲」が決まる（Unicode の決まり。わざと長くした形・サロゲートの値を最初から弾く）
        size_t n = 0;
        unsigned char lo = 0x80, hi = 0xBF;
        char32_t cp = 0;
        if (c >= 0xC2 && c <= 0xDF) { n = 2; cp = c & 0x1F; }
        else if (c >= 0xE0 && c <= 0xEF) { n = 3; cp = c & 0x0F; if (c == 0xE0) lo = 0xA0; if (c == 0xED) hi = 0x9F; }
        else if (c >= 0xF0 && c <= 0xF4) { n = 4; cp = c & 0x07; if (c == 0xF0) lo = 0x90; if (c == 0xF4) hi = 0x8F; }
        else { out += (wchar_t)0xFFFD; i++; continue; }   // 先頭に来てはいけないバイト

        size_t k = 1;
        for (; k < n && i + k < size; k++)
        {
            const unsigned char cc = (unsigned char)s[i + k];
            if (cc < lo || cc > hi) break;
            cp = (cp << 6) | (cc & 0x3F);
            lo = 0x80; hi = 0xBF;   // 3バイト目からは、いつも 80〜BF
        }
        if (k < n)   // 途中で切れた：そこまでを1つの壊れた文字にする（Windows の関数と同じ数え方）
        {
            out += (wchar_t)0xFFFD;
            i += k;
            continue;
        }
        i += n;
        if (sizeof(wchar_t) == 2 && cp >= 0x10000)   // 2バイトの wchar_t には入らない → 2つに分けて入れる（サロゲートペア）
        {
            cp -= 0x10000;
            out += (wchar_t)(0xD800 + (cp >> 10));
            out += (wchar_t)(0xDC00 + (cp & 0x3FF));
        }
        else
            out += (wchar_t)cp;
    }
    return out;
}

// ワイド文字 → UTF-8
inline std::string ToUtf8(const std::wstring& w)
{
    std::string out;
    out.reserve(w.size() * 3);
    const size_t size = w.size();
    for (size_t i = 0; i < size; i++)
    {
        char32_t cp = (char32_t)w[i];
        if (sizeof(wchar_t) == 2 && cp >= 0xD800 && cp <= 0xDBFF && i + 1 < size
            && (char32_t)w[i + 1] >= 0xDC00 && (char32_t)w[i + 1] <= 0xDFFF)   // 2つに分けた文字を1つに戻す
        {
            cp = 0x10000 + ((cp - 0xD800) << 10) + ((char32_t)w[i + 1] - 0xDC00);
            i++;
        }
        else if ((cp >= 0xD800 && cp <= 0xDFFF) || cp > 0x10FFFF)
            cp = 0xFFFD;   // 片方だけの分けた文字など

        if (cp < 0x80) out += (char)cp;
        else if (cp < 0x800) { out += (char)(0xC0 | (cp >> 6)); out += (char)(0x80 | (cp & 0x3F)); }
        else if (cp < 0x10000) { out += (char)(0xE0 | (cp >> 12)); out += (char)(0x80 | ((cp >> 6) & 0x3F)); out += (char)(0x80 | (cp & 0x3F)); }
        else { out += (char)(0xF0 | (cp >> 18)); out += (char)(0x80 | ((cp >> 12) & 0x3F)); out += (char)(0x80 | ((cp >> 6) & 0x3F)); out += (char)(0x80 | (cp & 0x3F)); }
    }
    return out;
}
