#include <windows/GLideN64_Windows.h>
#include <GLideN64.h>
#include <Config.h>
#include <N64.h>
#include <RSP.h>
#include <FrameBuffer.h>
#include <GLideNUI/GLideNUI.h>
#include <Graphics/Context.h>
#include <Graphics/Parameters.h>
#include <DisplayWindow.h>
#include <windows/ScreenShot.h>
#include <Graphics/OpenGLContext/ThreadedOpenGl/opengl_Wrapper.h>

using namespace opengl;

class DisplayWindowWindows : public DisplayWindow
{
public:
	DisplayWindowWindows() = default;

private:
	bool _start() override;
	void _stop() override;
	void _restart() override;
	void _swapBuffers() override;
	void _saveScreenshot() override;
	void _saveBufferContent(graphics::ObjectHandle _fbo, CachedTexture *_pTexture) override;
	bool _resizeWindow() override;
	void _changeWindow() override;
	void _readScreen(void **_pDest, long *_pWidth, long *_pHeight) override;
	void _readScreen2(void * _dest, int * _width, int * _height, int _front) override {}
	graphics::ObjectHandle _getDefaultFramebuffer() override;
	bool _borderlessDevice();
    bool _windowMetrics(u32 & _width, u32 & _height, u32 & _heightOffset) const;

    // At game start the plugin sizes the window to the configured resolution.
    // Later resizes (maximize, restore, drag) must follow the real client area.
    bool m_bUseConfiguredWindowSize = true;
};

// The shell paints its own menu bar as a child of the render window. When it is
// visible the window has to reserve room for it at the top; fullscreen hides the
// menu bar, so the reserved height is zero there. The game itself stays anchored
// above the status bar, which keeps it below the menu without moving the viewport.
static u32 MenuBarHeight(HWND _hWnd)
{
    HWND hMenuBar = FindWindowEx(_hWnd, nullptr, L"PJ64PlusMenuBar", nullptr);
    if (hMenuBar == nullptr || !IsWindowVisible(hMenuBar))
    {
        return 0;
    }
    RECT rect;
    if (!GetWindowRect(hMenuBar, &rect))
    {
        return 0;
    }
    return static_cast<u32>(rect.bottom - rect.top);
}

DisplayWindow & DisplayWindow::get()
{
	static DisplayWindowWindows video;
	return video;
}

bool DisplayWindowWindows::_start()
{
	FunctionWrapper::setThreadedMode(config.video.threadedVideo);

	FunctionWrapper::windowsStart();
    // A fresh start is the only moment the window is sized to the resolution
    // from the graphics settings. Runtime resizes follow the client area.
    m_bUseConfiguredWindowSize = true;
    return _resizeWindow();
}

void DisplayWindowWindows::_stop()
{
	FunctionWrapper::windowsStop();
}

void DisplayWindowWindows::_restart()
{
    // A plugin restart may come from the graphics settings, so apply the
    // configured windowed resolution again instead of keeping a user resize.
    m_bUseConfiguredWindowSize = true;
}

void DisplayWindowWindows::_swapBuffers()
{
    // Project64 does not forward window resizes to the video plugin. Watch the
    // client area here so maximize, restore and manual resizes are picked up on
    // the next frame instead of leaving the game in a stale viewport.
    if (!m_bFullscreen)
    {
        u32 width = 0, height = 0, heightOffset = 0;
        if (_windowMetrics(width, height, heightOffset) &&
            (width != m_screenWidth || height != m_screenHeight || heightOffset != m_heightOffset))
        {
            m_bResizeWindow = true;
        }
    }

    //Don't let the command queue grow too big buy waiting on no more swap buffers being queued
	FunctionWrapper::WaitForSwapBuffersQueued();

	FunctionWrapper::windowsSwapBuffers();
}

void DisplayWindowWindows::_saveScreenshot()
{
	unsigned char * pixelData = NULL;
	GLint oldMode;
	glGetIntegerv(GL_READ_BUFFER, &oldMode);
	gfxContext.bindFramebuffer(graphics::bufferTarget::READ_FRAMEBUFFER, graphics::ObjectHandle::defaultFramebuffer);
	glReadBuffer(GL_FRONT);
	pixelData = (unsigned char*)malloc(m_screenWidth * m_screenHeight * 3);
	glReadPixels(0, m_heightOffset, m_screenWidth, m_screenHeight, GL_RGB, GL_UNSIGNED_BYTE, pixelData);
	if (graphics::BufferAttachmentParam(oldMode) == graphics::bufferAttachment::COLOR_ATTACHMENT0) {
		FrameBuffer * pBuffer = frameBufferList().getCurrent();
		if (pBuffer != nullptr)
			gfxContext.bindFramebuffer(graphics::bufferTarget::READ_FRAMEBUFFER, pBuffer->m_FBO);
	}
	glReadBuffer(oldMode);
	SaveScreenshot(m_strScreenDirectory, RSP.romname, m_screenWidth, m_screenHeight, pixelData);
	free( pixelData );
}

void DisplayWindowWindows::_saveBufferContent(graphics::ObjectHandle _fbo, CachedTexture *_pTexture)
{
	unsigned char * pixelData = NULL;
	GLint oldMode;
	glGetIntegerv(GL_READ_BUFFER, &oldMode);
	gfxContext.bindFramebuffer(graphics::bufferTarget::READ_FRAMEBUFFER, _fbo);
	pixelData = (unsigned char*)malloc(_pTexture->width * _pTexture->height * 3);
	glReadPixels(0, 0, _pTexture->width, _pTexture->height, GL_RGB, GL_UNSIGNED_BYTE, pixelData);
	if (graphics::BufferAttachmentParam(oldMode) == graphics::bufferAttachment::COLOR_ATTACHMENT0) {
		FrameBuffer * pCurrentBuffer = frameBufferList().getCurrent();
		if (pCurrentBuffer != nullptr)
			gfxContext.bindFramebuffer(graphics::bufferTarget::READ_FRAMEBUFFER, pCurrentBuffer->m_FBO);
	}
	glReadBuffer(oldMode);
	SaveScreenshot(m_strScreenDirectory, RSP.romname, _pTexture->width, _pTexture->height, pixelData);
	free(pixelData);
}

void DisplayWindowWindows::_changeWindow()
{
	static LONG		windowedStyle;
	static LONG		windowedExStyle;
	static RECT		windowedRect;
	static HMENU	windowedMenu;

	if (!m_bFullscreen) {
		if (config.video.borderless == 0u) {
			DEVMODE fullscreenMode;
			memset(&fullscreenMode, 0, sizeof(DEVMODE));
			fullscreenMode.dmSize = sizeof(DEVMODE);
			fullscreenMode.dmPelsWidth = config.video.fullscreenWidth;
			fullscreenMode.dmPelsHeight = config.video.fullscreenHeight;
			fullscreenMode.dmBitsPerPel = 32;
			fullscreenMode.dmDisplayFrequency = config.video.fullscreenRefresh;
			fullscreenMode.dmFields = DM_BITSPERPEL | DM_PELSWIDTH | DM_PELSHEIGHT | DM_DISPLAYFREQUENCY;

			if (ChangeDisplaySettings(&fullscreenMode, CDS_FULLSCREEN) != DISP_CHANGE_SUCCESSFUL) {
				MessageBoxW(NULL, L"Failed to change display mode", pluginNameW, MB_ICONERROR | MB_OK);
				return;
			}
		}

		ShowCursor( FALSE );

		windowedMenu = GetMenu( hWnd );

		if (windowedMenu)
			SetMenu( hWnd, NULL );

		if (hStatusBar)
			ShowWindow( hStatusBar, SW_HIDE );

		windowedExStyle = GetWindowLong( hWnd, GWL_EXSTYLE );
		windowedStyle = GetWindowLong( hWnd, GWL_STYLE );

		SetWindowLong( hWnd, GWL_EXSTYLE, WS_EX_APPWINDOW | WS_EX_TOPMOST );
		SetWindowLong( hWnd, GWL_STYLE, WS_POPUP );

		GetWindowRect( hWnd, &windowedRect );

		m_bFullscreen = true;
		_resizeWindow();
	} else {
		ChangeDisplaySettings( NULL, 0 );

		ShowCursor( TRUE );

		if (windowedMenu)
			SetMenu( hWnd, windowedMenu );

		if (hStatusBar)
			ShowWindow( hStatusBar, SW_SHOW );

		SetWindowLong( hWnd, GWL_STYLE, windowedStyle );
		SetWindowLong( hWnd, GWL_EXSTYLE, windowedExStyle );
		SetWindowPos( hWnd, NULL, windowedRect.left, windowedRect.top, 0, 0, SWP_NOZORDER | SWP_NOSIZE );

		m_bFullscreen = false;
        // Returning from fullscreen must restore the configured windowed size,
        // not keep the fullscreen-sized client area.
        m_bUseConfiguredWindowSize = true;
        _resizeWindow();
	}
}

namespace {
struct Monitors
{
	std::vector<HMONITOR> hMonitors;
	std::vector<RECT> rcMonitors;

	static BOOL CALLBACK MonitorEnum(HMONITOR hMon, HDC /*hdc*/, LPRECT lprcMonitor, LPARAM pData)
	{
		auto pMonitors = reinterpret_cast<Monitors*>(pData);
		pMonitors->hMonitors.push_back(hMon);
		pMonitors->rcMonitors.push_back(*lprcMonitor);
		return TRUE;
	}

	Monitors()
	{
		EnumDisplayMonitors(0, 0, MonitorEnum, (LPARAM)this);
	}
};
}


bool DisplayWindowWindows::_borderlessDevice()
{
	std::wstring deviceName{ config.video.deviceName };
	if (deviceName.empty()) {
		DEVMODE deviceMode;
		if (EnumDisplaySettings(NULL, ENUM_CURRENT_SETTINGS, &deviceMode) != 0) {
			m_screenWidth = static_cast<u32>(deviceMode.dmPelsWidth);
			m_screenHeight = static_cast<u32>(deviceMode.dmPelsHeight);
			m_heightOffset = 0;
			_setBufferSize();
			return (SetWindowPos(hWnd, NULL, 0, 0, m_screenWidth + 1, m_screenHeight, SWP_NOACTIVATE | SWP_NOZORDER | SWP_SHOWWINDOW) == TRUE);
		}
	}

	Monitors monitors;
	MONITORINFOEX minfo;
	minfo.cbSize = sizeof(MONITORINFOEX);
	for (size_t i = 0; i < monitors.hMonitors.size(); ++i) {
		if (GetMonitorInfo(monitors.hMonitors[i], &minfo) && deviceName == minfo.szDevice) {
			int X = monitors.rcMonitors[i].left;
			int Y = monitors.rcMonitors[i].top;
			m_screenWidth = std::abs(monitors.rcMonitors[i].right - monitors.rcMonitors[i].left);
			m_screenHeight = std::abs(monitors.rcMonitors[i].top - monitors.rcMonitors[i].bottom);
			m_heightOffset = 0;
			_setBufferSize();
			return (SetWindowPos(hWnd, NULL, X, Y, m_screenWidth + 1, m_screenHeight, SWP_NOACTIVATE | SWP_NOZORDER | SWP_SHOWWINDOW) == TRUE);
		}
	}
	return false;
}

bool DisplayWindowWindows::_windowMetrics(u32 & _width, u32 & _height, u32 & _heightOffset) const
{
    RECT clientRect;
    if (hWnd == nullptr || !GetClientRect(hWnd, &clientRect))
        return false;

    u32 statusHeight = 0;
    if (hStatusBar != nullptr && IsWindowVisible(hStatusBar))
    {
        RECT statusRect;
        if (GetWindowRect(hStatusBar, &statusRect))
            statusHeight = static_cast<u32>(statusRect.bottom - statusRect.top);
    }

    const u32 menuHeight = MenuBarHeight(hWnd);
    const u32 clientWidth = static_cast<u32>(clientRect.right - clientRect.left);
    const u32 clientHeight = static_cast<u32>(clientRect.bottom - clientRect.top);
    if (clientWidth == 0 || clientHeight <= statusHeight + menuHeight)
        return false;

    _width = clientWidth;
    _height = clientHeight - statusHeight - menuHeight;
    _heightOffset = statusHeight;
    return true;
}

bool DisplayWindowWindows::_resizeWindow()
{
	RECT windowRect, statusRect, toolRect;

	windowRect = statusRect = toolRect = { 0 };

	if (m_bFullscreen) {
		if (config.video.borderless != 0u && _borderlessDevice())
			return true;

		m_screenWidth = config.video.fullscreenWidth;
		m_screenHeight = config.video.fullscreenHeight;
		m_heightOffset = 0;
		_setBufferSize();

		return (SetWindowPos(hWnd, NULL, 0, 0, m_screenWidth, m_screenHeight, SWP_NOACTIVATE | SWP_NOZORDER | SWP_SHOWWINDOW) == TRUE);
    }

    // A maximized shell window stays maximized: the game fills the existing
    // client area instead of shrinking back to the configured windowed size.
    if (hWnd != nullptr && IsZoomed(hWnd))
        m_bUseConfiguredWindowSize = false;

    if (!m_bUseConfiguredWindowSize)
    {
        // Windowed runtime resize: use the real client area without moving or
        // resizing the window, so maximize and free resizing both work.
        u32 width = 0, height = 0, heightOffset = 0;
        if (!_windowMetrics(width, height, heightOffset))
            return true; // keep the last valid size and try again next frame

        m_screenWidth = width;
        m_screenHeight = height;
        m_heightOffset = heightOffset;
        _setBufferSize();
        return true;
    }

    m_bUseConfiguredWindowSize = false;
    m_screenWidth = m_width = config.video.windowedWidth;
    m_screenHeight = config.video.windowedHeight;
    _setBufferSize();

    GetClientRect(hWnd, &windowRect);

    if (hStatusBar != nullptr && IsWindowVisible(hStatusBar))
        GetWindowRect(hStatusBar, &statusRect);

    if (hToolBar)
        GetWindowRect(hToolBar, &toolRect);

    m_heightOffset = (statusRect.bottom - statusRect.top);
    // Grow the window by the shell menu bar height. The game stays anchored
    // above the status bar, so the extra space at the top is exactly where
    // the menu bar sits and the image never overlaps it.
    const u32 menuHeight = MenuBarHeight(hWnd);
    windowRect.right = windowRect.left + config.video.windowedWidth - 1;
    windowRect.bottom = windowRect.top + config.video.windowedHeight - 1 + m_heightOffset + menuHeight;

    AdjustWindowRect(&windowRect, GetWindowLong(hWnd, GWL_STYLE), GetMenu(hWnd) != NULL);

    const BOOL result = SetWindowPos(hWnd, NULL, 0, 0, windowRect.right - windowRect.left + 1,
                                     windowRect.bottom - windowRect.top + 1 + toolRect.bottom - toolRect.top + 1, SWP_NOACTIVATE | SWP_NOZORDER | SWP_NOMOVE);

    // The window manager may round or clamp the requested size, so take the
    // resulting client area as the truth.
    u32 width = 0, height = 0, heightOffset = 0;
    if (_windowMetrics(width, height, heightOffset))
    {
        m_screenWidth = width;
        m_screenHeight = height;
        m_heightOffset = heightOffset;
        _setBufferSize();
    }
    return result == TRUE;
}

void DisplayWindowWindows::_readScreen(void **_pDest, long *_pWidth, long *_pHeight)
{
	*_pWidth = m_width;
	*_pHeight = m_height;

	*_pDest = malloc(m_height * m_width * 3);
	if (*_pDest == nullptr)
		return;

#ifndef GLESX
	GLint oldMode;
	glGetIntegerv(GL_READ_BUFFER, &oldMode);
	gfxContext.bindFramebuffer(graphics::bufferTarget::READ_FRAMEBUFFER, graphics::ObjectHandle::defaultFramebuffer);
	glReadBuffer(GL_FRONT);
	glReadPixels(0, m_heightOffset, m_width, m_height, GL_BGR_EXT, GL_UNSIGNED_BYTE, *_pDest);
	if (graphics::BufferAttachmentParam(oldMode) == graphics::bufferAttachment::COLOR_ATTACHMENT0) {
		FrameBuffer * pBuffer = frameBufferList().getCurrent();
		if (pBuffer != nullptr)
			gfxContext.bindFramebuffer(graphics::bufferTarget::READ_FRAMEBUFFER, pBuffer->m_FBO);
	}
	glReadBuffer(oldMode);
#else
	glReadPixels(0, m_heightOffset, m_width, m_height, GL_RGB, GL_UNSIGNED_BYTE, *_pDest);
#endif
}

graphics::ObjectHandle DisplayWindowWindows::_getDefaultFramebuffer()
{
	return graphics::ObjectHandle::null;
}
