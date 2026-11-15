#include "SixEngine.h"
#include "Core/EntryPoint.h"
#include "SEditorApp.h"
#include "Log.h"

namespace Six {
    SApplication* CreateApplication() {
        return new SixEditor::SEditorApp();
    }
    SLogger* CreateLogger() {
        return new SixEditor::SELogWin();
    }
}

int main(int argc, char** argv) {
    return Six::RunApplication();
}
