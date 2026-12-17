#include "pch.h"
#include "ByteBuffer.h"
#include "LocalizationService.h"
#include "Logger.h"
#include "MagpieExtApi.h"
#include "StrHelper.h"
#include <jxl/codestream_header.h>
#include <jxl/color_encoding.h>
#include <jxl/encode.h>
#include <jxl/encode_cxx.h>
#include <jxl/thread_parallel_runner.h>
#include <jxl/thread_parallel_runner_cxx.h>
#include <jxl/types.h>

using namespace MagpieExtJXL;

static wil::zstring_view IMAGE_QUALITY_OPTION_ID = "imageQuality";
// 对应 distance=0.6，经测试图像质量损失非常小
static constexpr float IMAGE_QUALITY_DEFAULT_VALUE = 0.8f;

static wil::zstring_view EFFORT_OPTION_ID = "effort";
static constexpr int EFFORT_DEFAULT_VALUE = 7;

static bool WriteFile(HANDLE hFile, std::span<const uint8_t> data) noexcept {
	DWORD written;
	if (!::WriteFile(hFile, data.data(), (DWORD)data.size(), &written, nullptr)) {
		Logger::Get().Win32Error("WriteFile 失败");
		return false;
	}

	if (written < data.size()) {
		Logger::Get().Error("WriteFile 未写入全部数据");
		return false;
	}

	return true;
}

static HRESULT EncodeJxl(
	const MagpieOptionValue* optionValues,
	uint32_t optionValueCount,
	const char* fileName,
	uint32_t imageWidth,
	uint32_t imageHeight,
	const uint8_t* pixelData,
	uint64_t pixelDataSize,
	uint32_t rowPitch,
	MagpieColorKind colorKind
) noexcept {
	float imageQuality = IMAGE_QUALITY_DEFAULT_VALUE;
	int effort = EFFORT_DEFAULT_VALUE;
	for (uint32_t i = 0; i < optionValueCount; ++i) {
		std::string_view optionId(optionValues[i].id);

		if (optionId == IMAGE_QUALITY_OPTION_ID) {
			imageQuality = optionValues[i].floatValue;
		} else if (optionId == EFFORT_OPTION_ID) {
			effort = optionValues[i].intValue;
		}
	}

	bool isLossless = IsApprox(imageQuality, 1.0f);

	JxlEncoderPtr encoder = JxlEncoderMake(nullptr);
	JxlThreadParallelRunnerPtr runner = JxlThreadParallelRunnerMake(
		nullptr, JxlThreadParallelRunnerDefaultNumWorkerThreads());

	JxlEncoderStatus status =
		JxlEncoderSetParallelRunner(encoder.get(), JxlThreadParallelRunner, runner.get());
	if (status != JXL_ENC_SUCCESS) {
		Logger::Get().Error("JxlEncoderSetParallelRunner 失败");
		return E_FAIL;
	}

	JxlBasicInfo basicInfo;
	JxlEncoderInitBasicInfo(&basicInfo);
	basicInfo.xsize = imageWidth;
	basicInfo.ysize = imageHeight;
	// 输入格式是 R16G16B16_UINT16
	basicInfo.bits_per_sample = 16;

	// 无损压缩下 uses_original_profile 必须设为 true；有损压缩下一般设为 false，否则会
	// 有块状伪影，见 https://github.com/libjxl/libjxl/issues/4552
	if (isLossless) {
		basicInfo.uses_original_profile = JXL_TRUE;
	}
	
	status = JxlEncoderSetBasicInfo(encoder.get(), &basicInfo);
	if (status != JXL_ENC_SUCCESS) {
		Logger::Get().Error("JxlEncoderSetBasicInfo 失败");
		return E_FAIL;
	}

	JxlColorEncoding colorEncoding = {};

	// SDR - 色域: sRGB    传递函数: sRGB
	// WCG - 色域: BT.2020 传递函数: 伽马 2.4
	// HDR - 色域: BT.2020 传递函数: PQ
	if (colorKind == MagpieColorKindSDR) {
		JxlColorEncodingSetToSRGB(&colorEncoding, JXL_FALSE);
	} else {
		colorEncoding.color_space = JXL_COLOR_SPACE_RGB;
		colorEncoding.white_point = JXL_WHITE_POINT_D65;
		colorEncoding.primaries = JXL_PRIMARIES_2100;

		if (colorKind == MagpieColorKindWCG) {
			colorEncoding.transfer_function = JXL_TRANSFER_FUNCTION_GAMMA;
			colorEncoding.gamma = 1.0 / 2.4;
		} else {
			colorEncoding.transfer_function = JXL_TRANSFER_FUNCTION_PQ;
		}
	}
	
	status = JxlEncoderSetColorEncoding(encoder.get(), &colorEncoding);
	if (status != JXL_ENC_SUCCESS) {
		Logger::Get().Error("JxlEncoderSetColorEncoding 失败");
		return E_FAIL;
	}

	JxlEncoderFrameSettings* frameSettings =
		JxlEncoderFrameSettingsCreate(encoder.get(), nullptr);
	if (!frameSettings) {
		Logger::Get().Error("JxlEncoderFrameSettingsCreate 失败");
		return E_FAIL;
	}

	if (isLossless) {
		// 无损压缩
		status = JxlEncoderSetFrameLossless(frameSettings, JXL_TRUE);
		if (status != JXL_ENC_SUCCESS) {
			Logger::Get().Error("JxlEncoderSetFrameLossless 失败");
			return E_FAIL;
		}
	} else {
		// imageQuality 0.0 -> distance 3.0
		// imageQuality 1.0 -> distance 0.0
		float distance = (1.0f - imageQuality) * 3.0f;
		status = JxlEncoderSetFrameDistance(frameSettings, distance);
		if (status != JXL_ENC_SUCCESS) {
			Logger::Get().Error("JxlEncoderSetFrameDistance 失败");
			return E_FAIL;
		}
	}

	status = JxlEncoderFrameSettingsSetOption(frameSettings, JXL_ENC_FRAME_SETTING_EFFORT, effort);
	if (status != JXL_ENC_SUCCESS) {
		Logger::Get().Error("JxlEncoderFrameSettingsSetOption 失败");
		return E_FAIL;
	}
	
	JxlPixelFormat pixelFormat = { 3, JXL_TYPE_UINT16, JXL_NATIVE_ENDIAN, rowPitch };
	status = JxlEncoderAddImageFrame(
		frameSettings,
		&pixelFormat,
		pixelData,
		pixelDataSize
	);
	if (status != JXL_ENC_SUCCESS) {
		Logger::Get().Error("JxlEncoderAddImageFrame 失败");
		return E_FAIL;
	}

	JxlEncoderCloseInput(encoder.get());

	wil::unique_hfile hFile(CreateFile2(
		StrHelper::UTF8ToUTF16(fileName).c_str(),
		GENERIC_WRITE,
		0,
		CREATE_ALWAYS,
		nullptr
	));
	if (!hFile) {
		Logger::Get().Win32Error("CreateFile2 失败");
		return E_FAIL;
	}

	uint64_t bufferSize = 1024;
	ByteBuffer buffer(bufferSize, for_overwrite);

	uint8_t* nextOut = buffer.Data();
	uint64_t availOut = bufferSize;

	while (true) {
		status = JxlEncoderProcessOutput(encoder.get(), &nextOut, &availOut);
		if (status == JXL_ENC_SUCCESS) {
			// 最后一次写入
			if (nextOut != buffer.Data()) {
				WriteFile(hFile.get(), std::span(buffer.Data(), nextOut - buffer.Data()));
			}
			
			break;
		} else if (status != JXL_ENC_NEED_MORE_OUTPUT) {
			Logger::Get().Error("JxlEncoderProcessOutput 失败");
			return E_FAIL;
		}

		// 缓冲区满时写入文件
		if (nextOut == buffer.Data() + bufferSize) {
			WriteFile(hFile.get(), std::span(buffer.Data(), bufferSize));

			// 增加缓冲区容量
			bufferSize *= 2;
			buffer.Reset(bufferSize, for_overwrite);

			nextOut = buffer.Data();
			availOut = bufferSize;
		}
	}

	return S_OK;
}

static void MagpieExtEntryImpl(MagpieHostApi* hostApi, MagpieExtContext context) noexcept {
	Logger::Get().Initialize(hostApi, context);

	LocalizationService& ls = LocalizationService::Get();
	ls.Initialize(hostApi, context);

	// 记录 libjxl 版本
	{
		uint32_t version = JxlEncoderVersion();
		Logger::Get().Info(fmt::format("libjxl 版本: {}.{}.{}",
			version / 1000000, (version % 1000000) / 1000, version % 1000));
	}
	
	MagpieImageEncoderOptionDesc optionDescs[] = {
		{
			.id = IMAGE_QUALITY_OPTION_ID.c_str(),
			.name = ls.GetLocalizedString(StrId::OptionImageQuality),
			.description = ls.GetLocalizedString(StrId::OptionImageQualityDescription),
			.type = MagpieOptionTypeFloat,
			.floatOption = {
				.defaultValue = IMAGE_QUALITY_DEFAULT_VALUE,
				.minValue = 0.0f,
				.maxValue = 1.0f,
				.step = 0.01f
			}
		},
		{
			.id = EFFORT_OPTION_ID.c_str(),
			.name = ls.GetLocalizedString(StrId::OptionEffort),
			.description = ls.GetLocalizedString(StrId::OptionEffortDescription),
			.type = MagpieOptionTypeInt,
			.intOption = {
				.defaultValue = EFFORT_DEFAULT_VALUE,
				.minValue = 1,
				.maxValue = 10,
				.step = 1
			}
		}
	};

	MagpieImageEncoderDesc imageEncoderDesc = {
		.id = "jxl",
		.name = "JPEG XL",
		.fileExtension = "jxl",
		.description = ls.GetLocalizedString(StrId::EncoderDescription),
		.optionDescs = optionDescs,
		.optionCount = (uint32_t)std::size(optionDescs),
		.encode = &EncodeJxl
	};

	MagpieExtensionDesc extDesc = {
		.imageEncoderDescs = &imageEncoderDesc,
		.imageEncoderCount = 1
	};

	hostApi->registerExtension(context, &extDesc, MAGPIE_EXT_API_VERSION);
}

extern "C" __declspec(dllexport) void MAGPIE_EXT_ENTRY(
	MagpieHostApi* hostApi,
	MagpieExtContext context
) {
	MagpieExtEntryImpl(hostApi, context);
}
