# Magpie-Ext-JXL

<details>
<summary>中文版</summary>

这个扩展使 Magpie 可以导出 JPEG XL（.jxl）格式截图。虽然扩展本身的功能已经完善，但 Magpie 的扩展接口还不稳定，因此目前不建议使用。

### 参数

* **图像质量**: 值越大图像质量越高，1 表示无损压缩。
  * 这个参数映射到 libjxl 的 `distance` 参数，0 对应 `distance=3`，1 对应 `distance=0`。

* **压缩强度**: 更大的值可以提高压缩率，但会减慢编码速度。
  * 这个参数映射到 libjxl 的 `effort` 参数。

</details>

This extension enables [Magpie](https://github.com/Blinue/Magpie) to export screenshots in [JPEG XL](https://jpegxl.info/) (.jxl) format. The extension itself is feature-complete, but Magpie's extension API is still unstable, so its use is not recommended at this time.

### Parameters

* **Image quality**: Higher values produce better image quality, with 1 representing lossless compression.
  * Maps to libjxl's `distance` parameter: 0 corresponds to `distance=3`, while 1 corresponds to `distance=0`.

* **Effort**: Higher values provide better compression but increase encoding time.
  * Maps to libjxl's `effort` parameter.
