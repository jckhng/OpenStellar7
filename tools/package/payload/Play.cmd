@echo off
setlocal DisableDelayedExpansion
set "STELLAR7_SAFE_MODE=1"
set "SDL_FRAMEBUFFER_ACCELERATION=0"
set "SDL_RENDER_DRIVER=software"
"%~dp0stellar7.exe" --play %*
exit /b %ERRORLEVEL%
