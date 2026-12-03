#include "GLideN64_Windows.h"
#include "../PluginAPI.h"
#include "../GLideN64.h"
#include "../GLideNUI/GLideNUI.h"
#include "../Config.h"
#include <DisplayWindow.h>
#include <Revision.h>

void PluginAPI::DllAbout(void* _hParent)
{
	HWND hParentWnd = (HWND)_hParent;
	Config_LoadConfig();
	wchar_t strIniFolderPath[PLUGIN_PATH_SIZE];
	api().FindPluginPath(strIniFolderPath);
	RunAbout(strIniFolderPath);
}

void PluginAPI::CaptureScreen(const char * const _Directory)
{
	dwnd().setCaptureScreen(_Directory);
}

void PluginAPI::DllConfig(void* _hParent)
{
  HWND hParentWnd = (HWND)_hParent;
	Config_DoConfig(nullptr);
}

void PluginAPI::GetDllInfo(PLUGIN_INFO * PluginInfo)
{
	// Release 3.0.1 gebruikt de legacy Zilmar-spec (PLUGIN_TYPE_GFX = 2,
	// versie 0x0102-0x0104, MemoryBswaped vereist). Het GLideN64 PLUGIN_INFO
	// heet die velden Reserved1/Reserved2; de layout is identiek.
	PluginInfo->Version = 0x103;
	PluginInfo->Type = PLUGIN_TYPE_VIDEO;
	sprintf(PluginInfo->Name, "%s", pluginNameWithRevision);
	PluginInfo->Reserved1 = FALSE;  // NormalMemory
	PluginInfo->Reserved2 = TRUE;   // MemoryBswaped
}

void PluginAPI::DrawStatus(const char * lpString, int32_t RightAlign)
{
    // Save current OSD position
    int prevPos = config.onScreenDisplay.pos;
    if (RightAlign)
        config.onScreenDisplay.pos = Config::posTopRight;
    else
        config.onScreenDisplay.pos = Config::posTopLeft;
    // Show the message for a short interval (e.g., 2 seconds)
    dwnd().getDrawer().showMessage(lpString, std::chrono::milliseconds(2000));
    // Restore previous OSD position
    config.onScreenDisplay.pos = prevPos;
}
