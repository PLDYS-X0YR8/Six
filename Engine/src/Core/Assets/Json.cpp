#include "spch.h"
#include "../Log.h"
#include "Json.h"
#include <json.hpp>
#include <fstream>
#include <iostream>

namespace Six {

    SIXAPI Json SLoadJS(const SPath& path) {
        Json js;
        std::ifstream is(path.toAbs());
        if (!is.is_open()) {
            SIX_ERROR(std::string("[JsonUtils] Failed to open for reading: ") + path.ToString(), "Json");
            return js;
        }

        try {
            is >> js;
        }
        catch (const Json::parse_error& e) {
            SIX_ERROR(std::string("[JsonUtils] Parse error in ") + path.ToString() + ": " + e.what(), "Json");
        }
        return js;
    }
    SIXAPI bool SLoadJS(const SPath& path, Json& out) {
        std::ifstream is(path.toAbs());
        if (!is.is_open()) {
            SIX_ERROR(std::string("[JsonUtils] Failed to open for reading: ") + path.ToString(), "Json");
            return false;
        }

        try {
            is >> out;
            return true;
        }
        catch (const Json::parse_error& e) {
            SIX_ERROR(std::string("[JsonUtils] Parse error in ") + path.ToString() + ": " + e.what(), "Json");
            return false;
        }
    }

    SIXAPI Json SLoadJS(SPath& path) {
        Json js;
        std::ifstream is(path.toAbs());
        if (!is.is_open()) {
            SIX_ERROR(std::string("[JsonUtils] Failed to open for reading: ") + path.ToString(), "Json");
            return js;
        }

        try {
            is >> js;
        }
        catch (const Json::parse_error& e) {
            SIX_ERROR(std::string("[JsonUtils] Parse error in ") + path.ToString() + ": " + e.what(), "Json");
        }
        return js;
    }
    SIXAPI bool SLoadJS(SPath& path, Json& out) {
        std::ifstream is(path.toAbs());
        if (!is.is_open()) {
            SIX_ERROR(std::string("[JsonUtils] Failed to open for reading: ") + path.ToString(), "Json");
            return false;
        }

        try {
            is >> out;
            return true;
        }
        catch (const Json::parse_error& e) {
            SIX_ERROR(std::string("[JsonUtils] Parse error in ") + path.ToString() + ": " + e.what(), "Json");
            return false;
        }
    }

    SIXAPI std::string SDumpJS(const Json& in) {
        try {
            return in.dump(4);
        }
        catch (const Json::exception& e) {
            SIX_ERROR(std::string("[JsonUtils] Dump error: ") + e.what(), "Json");
            return "{}";
        }
    }

    SIXAPI bool SDumpJS(const SPath& path, const Json& in) {
        std::ofstream file(path.toAbs());
        if (!file.is_open()) {
            SIX_ERROR(std::string("[JsonUtils] Failed to open for writing: ") + path.ToString(), "Json");
            return false;
        }

        try {
            file << in.dump(4);
            return true;
        }
        catch (const Json::exception& e) {
            SIX_ERROR(std::string("[JsonUtils] Dump error to file ") + path.ToString() + ": " + e.what(), "Json");
            return false;
        }
    }
}