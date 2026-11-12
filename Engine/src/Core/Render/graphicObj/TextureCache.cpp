#include "spch.h"
#include "TextureCache.h"
#include <glm/glm.hpp>

namespace Six {
	std::shared_ptr<STexture> STextureCache::GetOrCreate(unsigned char r, unsigned char g, unsigned char b, unsigned char a) {
		// key = RGBA 8bit 打包
		const uint32_t key = (uint32_t)r
			| ((uint32_t)g << 8)
			| ((uint32_t)b << 16)
			| ((uint32_t)a << 24);
		auto it = m_cache.find(key);
		if (it != m_cache.end()) return it->second;

		// ★ 8bit -> float -> 再转回 8bit 是无损的:
		//   to8(x/255) == x (255*x/255+0.5 取整)
		const glm::vec3 col((float)r / 255.f, (float)g / 255.f, (float)b / 255.f);
		auto tex = std::shared_ptr<STexture>(STexture::MakeFromColor(1, 1, 4, col));
		if (!tex) return nullptr;
		m_cache[key] = tex;
		return tex;
	}

	void STextureCache::Clear() {
		m_cache.clear();
	}
}
