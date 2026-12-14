#pragma once
#include "MagpieExtApi.h"
#include "Singleton.h"

namespace MagpieExtJXL {

enum class StrId {
	EncoderDescription = 0,
	OptionImageQuality,
	OptionImageQualityDescription,
	OptionEffort,
	OptionEffortDescription
};

class LocalizationService : public Singleton<LocalizationService> {
	friend Singleton<LocalizationService>;

public:
	void Initialize(MagpieHostApi* hostApi, MagpieExtContext context) noexcept;

	const char* GetLocalizedString(StrId strId) const noexcept {
		return _langStrings[(uint32_t)strId];
	}

private:
	LocalizationService() = default;

	const char** _langStrings = nullptr;
};

}
