#include "spch.h"
#include "Utils.h"

namespace Six {
	namespace SUtils {
		void SIXAPI BeepSound(int HZ,int time) {
#ifdef _WIN32


			std::thread task{ [HZ,time]() {
				Beep(HZ,time);
				} };
			task.detach();
#endif
		}

        static std::wstring StringToWString(const std::string& str) {
            if (str.empty()) return std::wstring();
            int size_needed = MultiByteToWideChar(CP_UTF8, 0, &str[0], (int)str.size(), NULL, 0);
            std::wstring wstrTo(size_needed, 0);
            MultiByteToWideChar(CP_UTF8, 0, &str[0], (int)str.size(), &wstrTo[0], size_needed);
            return wstrTo;
        }

		std::string SIXAPI SUtils::FileDialog(const std::string& title, const std::string& filter)
		{
            wchar_t filename[MAX_PATH] = { 0 };

            OPENFILENAMEW ofn;
            ZeroMemory(&ofn, sizeof(OPENFILENAMEW));
            ofn.lStructSize = sizeof(OPENFILENAMEW);
            ofn.hwndOwner = GetActiveWindow(); // 绑定到当前窗口
            std::wstring wTitle = StringToWString(title);
            std::wstring wFilter = StringToWString(filter);
            ofn.lpstrFilter = wFilter.c_str();          // 过滤器
            ofn.lpstrFile = filename;          // 接收文件路径的缓冲区
            ofn.nMaxFile = MAX_PATH;
            ofn.lpstrTitle = wTitle.c_str();            // 对话框标题
            ofn.Flags = OFN_DONTADDTORECENT | OFN_FILEMUSTEXIST | OFN_NOCHANGEDIR;

            // 调用系统 API 打开对话框
            if (GetOpenFileNameW(&ofn))
            {
                // 将宽字符 (wchar_t) 转换为 UTF-8 的 std::string
                int size_needed = WideCharToMultiByte(CP_UTF8, 0, filename, -1, NULL, 0, NULL, NULL);
                std::string strTo(size_needed, 0);
                WideCharToMultiByte(CP_UTF8, 0, filename, -1, &strTo[0], size_needed, NULL, NULL);

                // 去掉末尾的 '\0'
                if (!strTo.empty() && strTo.back() == '\0') {
                    strTo.pop_back();
                }
                return strTo;
            }

            return "";
		}
		std::string SIXAPI SUtils::FileDialog(const std::wstring& title, const std::wstring& filter)
		{
            wchar_t filename[MAX_PATH] = { 0 };

            OPENFILENAMEW ofn;
            ZeroMemory(&ofn, sizeof(OPENFILENAMEW));
            ofn.lStructSize = sizeof(OPENFILENAMEW);
            ofn.hwndOwner = GetActiveWindow();
            ofn.lpstrFilter = filter.c_str();          // 过滤器
            ofn.lpstrFile = filename;          // 接收文件路径的缓冲区
            ofn.nMaxFile = MAX_PATH;
            ofn.lpstrTitle = title.c_str();            // 对话框标题
            ofn.Flags = OFN_DONTADDTORECENT | OFN_FILEMUSTEXIST | OFN_NOCHANGEDIR;

            // 调用系统 API 打开对话框
            if (GetOpenFileNameW(&ofn))
            {
                // 将宽字符 (wchar_t) 转换为 UTF-8 的 std::string
                int size_needed = WideCharToMultiByte(CP_UTF8, 0, filename, -1, NULL, 0, NULL, NULL);
                std::string strTo(size_needed, 0);
                WideCharToMultiByte(CP_UTF8, 0, filename, -1, &strTo[0], size_needed, NULL, NULL);

                // 去掉末尾的 '\0'
                if (!strTo.empty() && strTo.back() == '\0') {
                    strTo.pop_back();
                }
                return strTo;
            }

            return "";
		}
		std::string SIXAPI SUtils::FileDialog(const wchar_t* title, const wchar_t* filter)
		{
            wchar_t filename[MAX_PATH] = { 0 };

            OPENFILENAMEW ofn;
            ZeroMemory(&ofn, sizeof(OPENFILENAMEW));
            ofn.lStructSize = sizeof(OPENFILENAMEW);
            ofn.hwndOwner = GetActiveWindow();
            ofn.lpstrFilter = filter;          // 过滤器
            ofn.lpstrFile = filename;          // 接收文件路径的缓冲区
            ofn.nMaxFile = MAX_PATH;
            ofn.lpstrTitle = title;            // 对话框标题
            ofn.Flags = OFN_DONTADDTORECENT | OFN_FILEMUSTEXIST | OFN_NOCHANGEDIR;

            // 调用系统 API 打开对话框
            if (GetOpenFileNameW(&ofn))
            {
                // 将宽字符 (wchar_t) 转换为 UTF-8 的 std::string
                int size_needed = WideCharToMultiByte(CP_UTF8, 0, filename, -1, NULL, 0, NULL, NULL);
                std::string strTo(size_needed, 0);
                WideCharToMultiByte(CP_UTF8, 0, filename, -1, &strTo[0], size_needed, NULL, NULL);

                // 去掉末尾的 '\0'
                if (!strTo.empty() && strTo.back() == '\0') {
                    strTo.pop_back();
                }
                return strTo;
            }

            return "";
		}

		std::string SIXAPI SUtils::FileDialog(const char* title, const char* filter)
		{
            wchar_t filename[MAX_PATH] = { 0 };

            OPENFILENAMEW ofn;
            ZeroMemory(&ofn, sizeof(OPENFILENAMEW));
            ofn.lStructSize = sizeof(OPENFILENAMEW);
            ofn.hwndOwner = GetActiveWindow(); // 绑定到当前窗口
            std::wstring wTitle = StringToWString(title);
            std::wstring wFilter = StringToWString(filter);
            ofn.lpstrFilter = wFilter.c_str();          // 过滤器
            ofn.lpstrFile = filename;          // 接收文件路径的缓冲区
            ofn.nMaxFile = MAX_PATH;
            ofn.lpstrTitle = wTitle.c_str();            // 对话框标题
            ofn.Flags = OFN_DONTADDTORECENT | OFN_FILEMUSTEXIST | OFN_NOCHANGEDIR;

            // 调用系统 API 打开对话框
            if (GetOpenFileNameW(&ofn))
            {
                // 将宽字符 (wchar_t) 转换为 UTF-8 的 std::string
                int size_needed = WideCharToMultiByte(CP_UTF8, 0, filename, -1, NULL, 0, NULL, NULL);
                std::string strTo(size_needed, 0);
                WideCharToMultiByte(CP_UTF8, 0, filename, -1, &strTo[0], size_needed, NULL, NULL);

                // 去掉末尾的 '\0'
                if (!strTo.empty() && strTo.back() == '\0') {
                    strTo.pop_back();
                }
                return strTo;
            }

            return "";
		}
	}
}