#include "pch.h"
#include "LocalizationService.h"
#include "Logger.h"
#include "StrHelper.h"
#include <bcp47mrm.h>

namespace MagpieExtJXL {

static const char* EN_US_STRINGS[] = {
	"A next-generation, royalty-free image format that offers significantly better image quality and compression ratios than legacy JPEG",
	"Image quality",
	"A value of 1 indicates lossless compression",
	"Effort",
	"Higher values provide better compression but increase encoding time"
};

static const char* ZH_HANS_STRINGS[] = {
	"免版税的新一代图像编码格式，提供比传统 JPEG 更出色的图像质量和压缩比",
	"图像质量",
	"1.0 表示无损压缩",
	"压缩强度",
	"更大的值可以提高压缩率，但会减慢编码速度"
};

static std::pair<const wchar_t*, const char**> LANG_DATAS[] = {
	{ L"en-us", EN_US_STRINGS },
	{ L"zh-hans", ZH_HANS_STRINGS }
};

static std::wstring GetLangTag(MagpieHostApi* hostApi, MagpieExtContext context) noexcept {
	std::wstring result;

	const char* langTag;
	HRESULT hr = hostApi->getLanguage(context, &langTag);
	if (FAILED(hr)) {
		Logger::Get().ComError("MagpieHostApi::getLanguage 失败", hr);
		return result;
	}

	result = StrHelper::UTF8ToUTF16(langTag);
	// 处理 BCP 47 标记时不应区分大小写，因此转为小写
	StrHelper::ToLowerCase(result);
	return result;
}

void LocalizationService::Initialize(MagpieHostApi* hostApi, MagpieExtContext context) noexcept {
	_langStrings = EN_US_STRINGS;

	std::wstring langTag = GetLangTag(hostApi, context);
	if (langTag == L"en-us") {
		return;
	}

	// 双空结尾；sv 后缀很重要，隐式构造的 string_view 是空字符串
	std::wstring langList = StrHelper::Concat(langTag, L"\0en-us\0"sv);

	double bestScore = 0.0;
	for (const auto& [candidateLangTag, langStrings] : LANG_DATAS) {
		double score = 0.0;
		HRESULT hr = GetDistanceOfClosestLanguageInList(
			candidateLangTag, langList.data(), 0, &score);
		if (FAILED(hr)) {
			if (hr != HRESULT_FROM_WIN32(ERROR_NO_MATCH)) {
				Logger::Get().ComError("GetDistanceOfClosestLanguageInList 失败", hr);
			}
		}

		if (score > bestScore) {
			bestScore = score;
			_langStrings = langStrings;

			if (IsApprox(score, 1.0)) {
				break;
			}
		}
	}
}

}
