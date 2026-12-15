#pragma once
// ブラウザ版だけで使う sal.h（Windows SDK にしか無いヘッダーの代わり）
//   DirectXMath.h が読む。中身は「この引数は読むだけ」などの印（Visual Studio の検査用）で、
//   コンパイルの結果には関係ないので、全部「何も書かない」にする
//   Windows 版は Windows SDK の本物を使う（この場所は Windows 版の include に入れない）
#include <stddef.h>   // size_t（DirectXMath.h が使う。MSVC では何もしなくても有る）

#define _In_
#define _Out_
#define _Out_opt_
#define _Use_decl_annotations_
#define _In_reads_(n)
#define _In_reads_bytes_(n)
#define _Out_writes_(n)
#define _Out_writes_bytes_(n)
#define _Success_(e)
#define _Analysis_assume_(e)
