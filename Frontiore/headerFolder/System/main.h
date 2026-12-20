#pragma once

//windows.hがmin/maxをマクロ定義してしまい、std::min/std::maxと衝突するのを防ぐ
//windows.hをincludeするより前に定義しておく必要がある
#define NOMINMAX

//基本の入出力、C言語の時代からある、もっとも標準的な道具箱（Standard Input Outputの略）
#include <stdio.h>
//Windows専用の機能、ウィンドウを作るなどのWindowsで動くアプリを作るための最重要ツールボックス
#include <windows.h>
//バグを発見するための警告灯、プログラムが「想定外の動き」をしていないかをチェックするための道具
#include <assert.h>
//関数を柔軟に扱うための道具、C++で「関数そのもの」を変数に入れたり、別の関数にプレゼントしたりするための高度な道具箱
#include <functional>
//国の言語や文化の設定、プログラムが動く地域（ロケール）の規則を扱うための道具箱
#include <locale.h>
//文字のまとまりを扱う、C++で「文字列」を圧倒的に扱いやすくするための道具箱
#include <string>
//サイズがピッタリ決まった数字の型、整数を扱うときの「箱の大きさ（ビット数）」を厳密に指定するための道具箱
#include <cstdint>

//コンパイラが出してくる特定の警告メッセージを、その場所だけピンポイントで非表示にするための高度なテクニック
//周りに影響を与えないための安全な書き方
#pragma warning(push) //現在の警告設定を一度保存
#pragma warning(disable:4005)//警告を無視
//4005はマクロが「マクロが二重に定義されているぞ」という警告の番号

#pragma warning(pop) //終わったら元の設定に戻す