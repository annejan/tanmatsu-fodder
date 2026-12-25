// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: GPL-3.0-or-later
//
// In place of the engine's ScriptingEngine.cpp: no JavaScript. The scripts
// make random maps; the Duktape interpreter that runs them is 97,000 lines.
// The class is the engine's own (Source/ScriptingEngine.hpp).

#include "stdafx.hpp"

cScriptingEngine::cScriptingEngine() : mContext(nullptr) {
}

cScriptingEngine::~cScriptingEngine() {
}

void cScriptingEngine::init() {
}

void cScriptingEngine::debuggerEnable() {
}

bool cScriptingEngine::Run(const std::string& pScript) {
    g_Debugger->Error("No scripts in this build: " + pScript);
    return false;
}
