#include "spch.h"
#include "GLShader.h"
#include <glad/glad.h>
#include <glfw3.h>
#include <glm/glm.hpp>
#include <glm/gtc/type_ptr.hpp>
#include "Core/Assets/FileSystem.h"

namespace Six {
    static bool checkCompileErrors(unsigned int shader, std::string type)
    {
        // ★ 初始化: 原来没初始化, 编译失败时是个未定义值
        int success = 0;
        char infoLog[1024];
        if (type != "PROGRAM")
        {
            glGetShaderiv(shader, GL_COMPILE_STATUS, &success);
            if (!success)
            {
                glGetShaderInfoLog(shader, 1024, NULL, infoLog);
                std::cerr << "ERROR::SHADER_COMPILATION_ERROR of type: " << type << "\n" << infoLog << "\n -- --------------------------------------------------- -- " << std::endl;
                return false;
            }
        }
        else
        {
            glGetProgramiv(shader, GL_LINK_STATUS, &success);
            if (!success)
            {
                glGetProgramInfoLog(shader, 1024, NULL, infoLog);
                std::cerr << "ERROR::PROGRAM_LINKING_ERROR of type: " << type << "\n" << infoLog << "\n -- --------------------------------------------------- -- " << std::endl;
                return false;
            }
        }
        return true;
    }

    S_GLShader::S_GLShader(const std::string& vert, const std::string& frag) {
        Compile(vert, frag);
    }

    // ★ 空壳: 不做任何 GL 调用(没有 program id)。资产系统用它当"待填充"的壳。
    S_GLShader::S_GLShader() {
    }

    bool S_GLShader::Compile(const std::string& vert, const std::string& frag) {
        std::string vertexShaderSource;
        std::string fragmentShaderSource;
        std::ifstream vShaderFile;
        std::ifstream fShaderFile;
        vShaderFile.exceptions(std::ifstream::failbit | std::ifstream::badbit);
        fShaderFile.exceptions(std::ifstream::failbit | std::ifstream::badbit);
        try
        {
            // ★ 窄路径按【ANSI 代码页】解释 -> 中文路径打不开。
            //   这里的窄串是 UTF-8(路径层约定), 转成宽字符再开。
            vShaderFile.open(Six::SPathToWide(vert));
            fShaderFile.open(Six::SPathToWide(frag));
            std::stringstream vShaderStream, fShaderStream;
            vShaderStream << vShaderFile.rdbuf();
            fShaderStream << fShaderFile.rdbuf();
            vShaderFile.close();
            fShaderFile.close();
            vertexShaderSource = vShaderStream.str();
            fragmentShaderSource = fShaderStream.str();
        }
        catch (std::ifstream::failure& e)
        {
            std::cout << "ERROR::SHADER::FILE_NOT_SUCCESSFULLY_READ: " << e.what() << std::endl;
            return false;
        }
        const char* vss = vertexShaderSource.c_str();
        const char* fss = fragmentShaderSource.c_str();
        GLuint vs = glCreateShader(GL_VERTEX_SHADER);
        glShaderSource(vs, 1, &vss, nullptr);
        glCompileShader(vs);
        if (!checkCompileErrors(vs, "VERTEX")) {
            glDeleteShader(vs);
            return false;
        }

        GLuint fs = glCreateShader(GL_FRAGMENT_SHADER);
        glShaderSource(fs, 1, &fss, nullptr);
        glCompileShader(fs);
        if (!checkCompileErrors(fs, "FRAGMENT")) {
            glDeleteShader(vs);
            glDeleteShader(fs);
            return false;
        }

        m_id = glCreateProgram();
        glAttachShader(m_id, vs);
        glAttachShader(m_id, fs);
        glLinkProgram(m_id);
        const bool linked = checkCompileErrors(m_id, "PROGRAM");
        glDeleteShader(vs);
        glDeleteShader(fs);
        return linked;
    }

    S_GLShader* S_GLShader::Create(const std::string& vert, const std::string& frag) {
        return new S_GLShader(vert, frag);
    }

    S_GLShader* S_GLShader::Create() {
        return new S_GLShader();
    }

    S_GLShader::~S_GLShader() {
        if (m_id) {
            glDeleteProgram(m_id);
            m_id = 0;
        }
    }

    void S_GLShader::Bind() const {
        glUseProgram(m_id);
    }
    void S_GLShader::Unbind() const {
        glUseProgram(0);
    }

    // 🌟 核心重构：所有 SetUniform 共用的位置获取逻辑
    int S_GLShader::GetUniformLocation(const std::string& name) {
        auto it = m_locationCache.find(name);
        if (it != m_locationCache.end()) {
            return it->second;
        }

        int location = glGetUniformLocation(m_id, name.c_str());
        m_locationCache[name] = location;
        return location;
    }

    void S_GLShader::SetUniform(const std::string& name, int v) {
        int loc = GetUniformLocation(name);
        if (loc != -1) glUniform1i(loc, v);
    }

    void S_GLShader::SetUniform(const std::string& name, float v) {
        int loc = GetUniformLocation(name);
        if (loc != -1) glUniform1f(loc, v);
    }

    void S_GLShader::SetUniform(const std::string& name, bool v) {
        int loc = GetUniformLocation(name);
        if (loc != -1) glUniform1i(loc, v);
    }

    void S_GLShader::SetUniform(const std::string& name, float v1, float v2) {
        int loc = GetUniformLocation(name);
        if (loc != -1) glUniform2f(loc, v1, v2);
    }

    void S_GLShader::SetUniform(const std::string& name, float v1, float v2, float v3) {
        int loc = GetUniformLocation(name);
        if (loc != -1) glUniform3f(loc, v1, v2, v3);
    }

    void S_GLShader::SetUniform(const std::string& name, float v1, float v2, float v3, float v4) {
        int loc = GetUniformLocation(name);
        if (loc != -1) glUniform4f(loc, v1, v2, v3, v4);
    }

    void S_GLShader::SetUniform(const std::string& name, glm::vec2 v) {
        int loc = GetUniformLocation(name);
        if (loc != -1) glUniform2f(loc, v.x, v.y);
    }

    void S_GLShader::SetUniform(const std::string& name, glm::vec3 v) {
        int loc = GetUniformLocation(name);
        if (loc != -1) glUniform3f(loc, v.x, v.y, v.z);
    }

    void S_GLShader::SetUniform(const std::string& name, glm::vec4 v) {
        int loc = GetUniformLocation(name);
        if (loc != -1) glUniform4f(loc, v.x, v.y, v.z, v.w);
    }

    void S_GLShader::SetUniform(const std::string& name, glm::mat4 m) {
        int loc = GetUniformLocation(name);
        if (loc != -1) glUniformMatrix4fv(loc, 1, GL_FALSE, glm::value_ptr(m));
    }

    void S_GLShader::SetUniform(const std::string& name, STexture* texture, int slot) {
        int loc = GetUniformLocation(name);
        if (loc != -1) {
            texture->Bind(slot);
            glUniform1i(loc, slot);
        }
    }
}