#include <Windows.h>
#include <string>

#include "PluginSetup.h"
#include "LH/LHCore.h"      // mandatory core functions
#include "LH/CallbackCore.h"
#include "src/mod_state.hpp"

// Unload function, remove callbacks here
YYTKStatus PluginUnload()
{
    if (LHCore::pUnregisterModule != nullptr)
    {
        LHCore::pUnregisterModule(gPluginName);
    }
    CustomCardMod::ShutdownMod();
    return YYTK_OK;
}

void InstallPatches()
{
    bool installedAny = false;
    if (LHCore::pInstallPostPatch != nullptr)
    {
        LHCore::pInstallPostPatch(CustomCardMod::CodePostPatch);
        installedAny = true;
    }
    if (LHCore::pInstallPrePatch != nullptr)
    {
        LHCore::pInstallPrePatch(CustomCardMod::CodePrePatch);
        installedAny = true;
    }

    if (installedAny)
    {
        CustomCardMod::Gml::Log(CLR_GREEN, "Registered with LoopHeroCallbackCore; waiting for first main-thread tick.");
    }
    else
    {
        CustomCardMod::Gml::Log(CLR_RED, "Failed to resolve CallbackCore patch installers.");
    }
}

// Entry
DllExport YYTKStatus PluginEntry(
    YYTKPlugin* PluginObject // A pointer to the dedicated plugin object
)
{
    CustomCardMod::Gml::InitPaths();
    CustomCardMod::Gml::Log(CLR_GOLD, "Custom Card Mod loaded.");

    LHCore::CoreReadyPack* pack = new LHCore::CoreReadyPack(PluginObject, InstallPatches); // InstallPatches will be ran as soon as CallbackCore is ready.
    PluginObject->PluginUnload = PluginUnload;
    CloseHandle(CreateThread(NULL, 0, (LPTHREAD_START_ROUTINE)LHCore::ResolveCore, (LPVOID)pack, 0, NULL)); // Wait for LHCC
    return YYTK_OK; // Successful PluginEntry.
}

BOOL APIENTRY DllMain(HMODULE hModule,
                      DWORD ul_reason_for_call,
                      LPVOID lpReserved)
{
    switch (ul_reason_for_call)
    {
    case DLL_PROCESS_ATTACH:
        DllHandle = hModule; // save our module handle
    case DLL_THREAD_ATTACH:
    case DLL_THREAD_DETACH:
    case DLL_PROCESS_DETACH:
        break;
    }
    return TRUE;
}
