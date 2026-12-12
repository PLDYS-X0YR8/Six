#include "spch.h"
#include "IconLoader.h"
#include <stb_image.h>
#include <cstdint>
#include <cstring>

namespace Six {
	namespace {
		inline uint16_t RdU16(const unsigned char* p) {
			return (uint16_t)(p[0] | (p[1] << 8));
		}
		inline uint32_t RdU32(const unsigned char* p) {
			return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
		}
		const unsigned char kPngSig[8] = { 0x89, 'P', 'N', 'G', 0x0D, 0x0A, 0x1A, 0x0A };

		bool ReadFileBytes(const SPath& path, std::vector<unsigned char>& out) {
			// ★ 用 filesystem::path(Windows 上是宽路径)开文件 —— 避开 ANSI 解码坑
			std::ifstream f(path.toAbs(), std::ios::binary);
			if (!f) return false;
			f.seekg(0, std::ios::end);
			const std::streamoff n = f.tellg();
			if (n <= 0) return false;
			f.seekg(0, std::ios::beg);
			out.resize((size_t)n);
			if (!f.read((char*)out.data(), n)) return false;
			return true;
		}

		// 按掩码从像素值里取一个通道并缩放到 0-255
		unsigned char MaskExtract(uint32_t v, uint32_t mask) {
			if (!mask) return 0;
			int shift = 0;
			while (shift < 32 && ((mask >> shift) & 1u) == 0u) ++shift;
			int bits = 0;
			uint32_t m = mask >> shift;
			while (m & 1u) { ++bits; m >>= 1; }
			if (bits <= 0) return 0;
			if (bits == 8) return (unsigned char)((v >> shift) & 0xFFu);
			const uint32_t maxVal = (1u << bits) - 1u;
			return (unsigned char)(((v >> shift) & maxVal) * 255u / maxVal);
		}

		// 解传统 DIB 形式的 ICO 内嵌图(BITMAPINFOHEADER 家族)
		//   布局: [DIB 头][调色板][XOR 像素][AND 掩码(1bpp)]
		bool DecodeDib(const unsigned char* d, size_t size, SIconImage& out, std::string& err) {
			if (size < 40) { err = "DIB 头不完整(少于 40 字节)"; return false; }
			const uint32_t bihSize = RdU32(d);
			if (bihSize < 40 || bihSize > size) { err = "DIB 头长度非法"; return false; }
			const int32_t biWidth = (int32_t)RdU32(d + 4);
			const int32_t biHeight = (int32_t)RdU32(d + 8);
			const uint16_t biBitCount = RdU16(d + 14);
			const uint32_t biCompression = RdU32(d + 16);
			const uint32_t biClrUsed = RdU32(d + 32);

			if (biWidth <= 0 || biHeight == 0) { err = "DIB 尺寸非法"; return false; }
			const bool topDown = biHeight < 0;
			const int w = biWidth;
			const int h = biHeight < 0 ? -biHeight : biHeight;

			size_t off = bihSize;
			uint32_t rmask = 0, gmask = 0, bmask = 0, amask = 0;
			const bool bitfields = (biCompression == 3);          // BI_BITFIELDS
			if (bitfields) {
				rmask = RdU32(d + 40);
				gmask = RdU32(d + 44);
				bmask = RdU32(d + 48);
				// BITMAPV4/V5 头(>=108)的掩码在头里; 裸 BITMAPINFOHEADER(40)的跟在头后面
				if (bihSize >= 56) amask = RdU32(d + 52);
				off = (bihSize >= 108) ? bihSize : 52;
				if (off > size) { err = "DIB 掩码越界"; return false; }
			}

			// 调色盘(<= 8bpp): 每项 4 字节 BGRA
			std::vector<unsigned char> pal;
			if (biBitCount <= 8) {
				const uint32_t palCount = biClrUsed ? biClrUsed : (1u << biBitCount);
				const size_t palBytes = (size_t)palCount * 4;
				if (off + palBytes > size) { err = "DIB 调色板越界"; return false; }
				pal.assign(d + off, d + off + palBytes);
				off += palBytes;
			}

			if (biBitCount != 1 && biBitCount != 4 && biBitCount != 8 &&
				biBitCount != 16 && biBitCount != 24 && biBitCount != 32) {
				err = "DIB 位深不支持: " + std::to_string(biBitCount) + " bpp";
				return false;
			}

			const size_t stride = (((size_t)w * biBitCount + 31) / 32) * 4;
			if (off + stride * (size_t)h > size) { err = "DIB 像素数据越界"; return false; }
			const unsigned char* px = d + off;

			// AND 掩码(1bpp, 行按 4 字节对齐): 只有 BI_RGB 才有
			const unsigned char* andMask = nullptr;
			size_t andStride = 0;
			if (!bitfields) {
				andStride = (((size_t)w + 31) / 32) * 4;
				if (off + stride * (size_t)h + andStride * (size_t)h <= size) {
					andMask = px + stride * (size_t)h;
				}
			}

			out.width = w;
			out.height = h;
			out.rgba.assign((size_t)w * (size_t)h * 4, 0);

			for (int y = 0; y < h; ++y) {
				// DIB 的像素是【自下而上】存的 -> 要翻过来
				const int srcY = topDown ? y : (h - 1 - y);
				const unsigned char* row = px + (size_t)srcY * stride;
				const unsigned char* mrow = andMask ? andMask + (size_t)srcY * andStride : nullptr;
				for (int x = 0; x < w; ++x) {
					unsigned char r = 0, g = 0, b = 0, a = 255;
					if (bitfields) {
						if (biBitCount != 32) {
							err = "BI_BITFIELDS 目前只支持 32bpp";
							return false;
						}
						const uint32_t v = (uint32_t)row[x * 4] | ((uint32_t)row[x * 4 + 1] << 8) |
							((uint32_t)row[x * 4 + 2] << 16) | ((uint32_t)row[x * 4 + 3] << 24);
						r = MaskExtract(v, rmask);
						g = MaskExtract(v, gmask);
						b = MaskExtract(v, bmask);
						a = amask ? MaskExtract(v, amask) : 255;
					}
					else {
						switch (biBitCount) {
						case 32:
							b = row[x * 4 + 0]; g = row[x * 4 + 1]; r = row[x * 4 + 2]; a = row[x * 4 + 3];
							break;
						case 24:
							b = row[x * 3 + 0]; g = row[x * 3 + 1]; r = row[x * 3 + 2];
							break;
						case 16: {
							// 16bpp 图标按 555 解释(Windows 传统格式)
							const uint16_t v = (uint16_t)(row[x * 2] | (row[x * 2 + 1] << 8));
							r = (unsigned char)(((v >> 10) & 0x1F) * 255 / 31);
							g = (unsigned char)(((v >> 5) & 0x1F) * 255 / 31);
							b = (unsigned char)((v & 0x1F) * 255 / 31);
							break;
						}
						case 8: {
							const size_t pi = (size_t)row[x] * 4;
							if (pi + 3 < pal.size()) { b = pal[pi]; g = pal[pi + 1]; r = pal[pi + 2]; a = pal[pi + 3]; }
							break;
						}
						case 4: {
							const unsigned char byte = row[x / 2];
							const unsigned idx = (unsigned)((x & 1) ? (byte & 0x0F) : (byte >> 4));
							const size_t pi = (size_t)idx * 4;
							if (pi + 3 < pal.size()) { b = pal[pi]; g = pal[pi + 1]; r = pal[pi + 2]; a = pal[pi + 3]; }
							break;
						}
						case 1: {
							const unsigned char byte = row[x / 8];
							const unsigned idx = (unsigned)((byte >> (7 - (x & 7))) & 0x01);
							const size_t pi = (size_t)idx * 4;
							if (pi + 3 < pal.size()) { b = pal[pi]; g = pal[pi + 1]; r = pal[pi + 2]; a = pal[pi + 3]; }
							break;
						}
						default:
							err = "DIB 位深不支持: " + std::to_string(biBitCount) + " bpp";
							return false;
						}
					}
					// AND 掩码: bit = 1 表示该像素透明
					if (mrow && (mrow[x >> 3] & (0x80u >> (x & 7)))) a = 0;

					unsigned char* dst = out.rgba.data() + ((size_t)y * (size_t)w + (size_t)x) * 4;
					dst[0] = r; dst[1] = g; dst[2] = b; dst[3] = a;
				}
			}
			return true;
		}
	}

	std::vector<SIconImage> DecodeIconContainer(const unsigned char* d, size_t size, std::string& err) {
		std::vector<SIconImage> out;
		err.clear();
		if (!d || size < 6) { err = "数据太短, 不是 ICO 容器"; return out; }
		if (d[0] != 0 || d[1] != 0) { err = "reserved != 0, 不是 ICO 容器"; return out; }
		const uint16_t type = RdU16(d + 2);
		const uint16_t count = RdU16(d + 4);
		if (type != 1) { err = "ICO type=" + std::to_string(type) + " (只支持 1=icon)"; return out; }
		if (count == 0) { err = "ICO 容器里没有图像"; return out; }
		if (size < 6 + (size_t)count * 16) { err = "ICO 目录被截断"; return out; }

		for (uint16_t i = 0; i < count; ++i) {
			const unsigned char* e = d + 6 + (size_t)i * 16;
			const uint32_t bytesInRes = RdU32(e + 8);
			const uint32_t imgOff = RdU32(e + 12);
			if ((size_t)imgOff > size || (size_t)imgOff + bytesInRes > size) {
				err += (err.empty() ? "" : "; ") + ("第 " + std::to_string(i) + " 项数据越界");
				continue;
			}
			const unsigned char* img = d + imgOff;
			SIconImage image;
			std::string sub;
			if (bytesInRes >= 8 && memcmp(img, kPngSig, 8) == 0) {
				// 内嵌整张 PNG -> 交给 stb_image
				int w = 0, h = 0, comp = 0;
				unsigned char* px = stbi_load_from_memory(img, (int)bytesInRes, &w, &h, &comp, 4);
				if (!px) {
					sub = std::string("内嵌 PNG 解码失败: ") +
						(stbi_failure_reason() ? stbi_failure_reason() : "未知原因");
				}
				else {
					image.width = w;
					image.height = h;
					image.rgba.assign(px, px + (size_t)w * (size_t)h * 4);
					stbi_image_free(px);
				}
			}
			else {
				DecodeDib(img, bytesInRes, image, sub);
			}
			if (!sub.empty()) {
				err += (err.empty() ? "" : "; ") + ("第 " + std::to_string(i) + " 项: " + sub);
				continue;
			}
			out.push_back(std::move(image));
		}
		return out;
	}

	std::vector<SIconImage> LoadIconFile(const SPath& path, std::string& err) {
		std::vector<SIconImage> out;
		err.clear();
		std::vector<unsigned char> bytes;
		if (!ReadFileBytes(path, bytes)) {
			err = "文件打不开或内容为空";
			return out;
		}
		if (bytes.size() > (size_t)INT_MAX) {
			err = "文件太大";
			return out;
		}
		// ICO 容器? (00 00 01 00)
		if (bytes.size() >= 4 && bytes[0] == 0 && bytes[1] == 0 && bytes[2] == 1 && bytes[3] == 0) {
			return DecodeIconContainer(bytes.data(), bytes.size(), err);
		}
		// 普通图片(PNG/JPG/BMP/TGA/PSD/GIF/HDR/PNM/PIC)
		int w = 0, h = 0, comp = 0;
		unsigned char* px = stbi_load_from_memory(bytes.data(), (int)bytes.size(), &w, &h, &comp, 4);
		if (!px) {
			err = std::string("stb_image 解码失败: ") +
				(stbi_failure_reason() ? stbi_failure_reason() : "未知原因");
			return out;
		}
		SIconImage img;
		img.width = w;
		img.height = h;
		img.rgba.assign(px, px + (size_t)w * (size_t)h * 4);
		stbi_image_free(px);
		out.push_back(std::move(img));
		return out;
	}
}
