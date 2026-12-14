#pragma once

// 文字の種類（どのフォントで描くか）。本文＝M PLUS 1p、見出し＝Noto Serif JP
//   TextRenderer.h（Windows 専用）から分けた：文字のアトラス（GlyphAtlas）はブラウザ版でも使うため
enum class FontRole { Body, Heading };
