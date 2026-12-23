Squabble test build (Windows x64)

No game data is included. You need your own copy of Quarrel for Xbox 360.

1. Extract the whole zip and start "Squabble Launcher.exe".
2. Press Browse and choose your game file: the zip, or the package inside it
   (a long name of letters and numbers, without an extension). The launcher
   checks it, then converts it. That takes a minute or two and is done once;
   later builds find the converted data again.
3. Type the name you want in the game, if you like. The Settings menu in the
   game changes the same name.
4. Leave the server for online matches as it is, unless you and your friends use
   one of your own. Everybody in a match needs the same. Default puts ours back.
5. Choose how the game is shown (a window, full screen or borderless full
   screen) and the resolution, then press Play.

F11 in the game switches between window and full screen.

The converted data, your progress and squabble.log (the game's messages, useful
when something goes wrong) are in %APPDATA%\Squabble\Squabble. Your game file is
only read, never changed.

Without the launcher: squabble-import.exe "<game file>" assets, then
squabble.exe --display windowed|fullscreen|borderless --resolution 1920x1080
(squabble-import needs SQUABBLE_FFMPEG set to tools\ffmpeg.exe).

tools\ffmpeg.exe is FFmpeg, a separate program under the LGPL; see
tools\ffmpeg-README.txt.
