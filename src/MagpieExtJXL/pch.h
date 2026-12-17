#pragma once

// pch.h: 这是预编译标头文件。
// 下方列出的文件仅编译一次，提高了将来生成的生成性能。
// 这还将影响 IntelliSense 性能，包括代码完成和许多代码浏览功能。
// 但是，如果此处列出的文件中的任何一个在生成之间有更新，它们全部都将被重新编译。
// 请勿在此处添加要频繁更新的文件，这将使得性能优势无效。

// Windows
#include <SDKDDKVer.h>
#include <Windows.h>
#include <windowsx.h>

// C++
#include <cstdlib>
#include <cassert>
#include <string>
#include <string_view>
#include <array>
#include <vector>
#include <span>

// WIL
#include <wil/resource.h>
#define WIL_ENABLE_EXCEPTIONS
#include <wil/stl.h>
#undef WIL_ENABLE_EXCEPTIONS

// fmt
#include <fmt/format.h>

using namespace std::string_literals;
using namespace std::string_view_literals;

namespace MagpieExtJXL {

// 表示默认初始化的标志
struct for_overwrite_t {
	explicit for_overwrite_t() = default;
};
constexpr inline for_overwrite_t for_overwrite{};

template <typename T>
constexpr inline T FLOAT_EPSILON = std::numeric_limits<T>::epsilon() * 100;

// 不支持 nan 和无穷大
template <typename T>
static bool IsApprox(T l, T r) noexcept {
	static_assert(std::is_floating_point_v<T>, "T 必须是浮点数类型");
	return std::abs(l - r) < FLOAT_EPSILON<T>;
}

}
