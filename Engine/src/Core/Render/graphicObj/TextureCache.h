#pragma once
#include "sixcore.h"
#include "Texture.h"
#include <memory>
#include <unordered_map>

namespace Six {
	// ★ 1x1 纯色/灰度贴图缓存
	//   为什么需要: 每个 generateMaterial 出来的材质要 6 张 1x1 贴图,
	//   而"纯白 mask / 纯白 AO / 平坦法线"这几张会被大量重复创建。
	//   key = RGBA 8bit 打包成一个 uint32。
	// ★ 生命周期: 缓存持有 shared_ptr<STexture>, 必须在 GL context 销毁前 Clear()
	//   (STexture 析构里要调 glDeleteTextures)。
	class SIXAPI STextureCache {
	public:
		static STextureCache& Get() {
			static STextureCache cache;
			return cache;
		}
		// ★ 拿一张 1x1 纯色贴图; 同色直接复用同一张 GL 纹理。
		//   统一用 4 通道 RGBA: shader 读 .r, 灰度贴图也走 .r, 格式统一 key 才准。
		std::shared_ptr<STexture> GetOrCreate(unsigned char r, unsigned char g, unsigned char b, unsigned char a = 255);
		// ★ 必须在 GL context 销毁前调
		void Clear();
	private:
		std::unordered_map<uint32_t, std::shared_ptr<STexture>> m_cache;
	};
}
