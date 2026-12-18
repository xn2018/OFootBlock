#pragma once

#include <RE/Skyrim.h>

namespace OFootBlock {
    // Registers the native functions used by the Papyrus script "OFootBlockAPI".
    bool RegisterPapyrusFunctions(RE::BSScript::IVirtualMachine* a_vm);
}  // namespace OFootBlock
