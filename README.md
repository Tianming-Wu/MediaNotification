<h1 align="center">MediaNotification</h1>

Project page: <a href="https://github.com/Tianming-Wu/MediaNotification" color="#15ff00" target="_blank">GitHub Repository</a>

This project features a simple notification popup for Windows, that displays media information and allow you to control media playback.

It is based on Windows Media Transfer API (C++/WinRT) and [Qt Opensource](https://www.qt.io/).

## Features
- Display media information (title, artist, album, cover art) in a popup notification.
- Control media playback (play/pause, next, previous) from the notification.
- Widget shows up when media state changed, or you pointed your mouse towards the trigger zone.

## Known issues / Not implemented features
- \*[*In progress*] The trigger zone is currently a fixed area at the top right (30%) of the screen.
- Currently, dragging the progress bar does not work. This is because the Media Transfer API does not support this feature well.
- \*[*In progress*] Dark mode is not supported. The current visual effect is only designed for light mode.

## Dependencies
- Qt 6.10 or later. Might work with earlier versions of Qt 6, but not tested.
- [Tianming-Wu/WindowsVisualEffect](https://github.com/Tianming-Wu/WindowsVisualEffect) for Acrylic effect.
- CMake 3.18 or later. You **can** change the min version to under 3.10 and it still works, but you will receive a warning on recent versions of CMake.

## Configuration
There is a configuration file `MediaNotification.ini` in the same directory as the executable. However, not all fields will appear by default.

It's suggested that you run the program and edit the configuration by the tray menu. Once the entry was edited, it shows up in the configuration file.


- `Don't show on update`: If checked, the widget will only show when media state changed, and will not show when playback state is changed. This significantly reduces the number of times the widget pops up.

- `Always show`: If checked, the widget will stay visible all the time.

- `Restart Acrylic Effect`: Reserved. This is for when acrylic effect stopped working correctly on my machine, but it might be caused by some other programs. You can ignore this one.

- `Force visual fallback`: If checked, the program uses only transparency and does not apply a window effect. This is for compatibility with older versions of Windows, or when the acrylic effect is not working correctly.


## Images

![Screenshot](./doc/screenshot-1.png)


## License
Since the project is based on Qt Opensource, it is licensed under the [GPLv3](https://www.gnu.org/licenses/gpl-3.0.html). You can also choose to use it under the terms of the [LGPLv3](https://www.gnu.org/licenses/lgpl-3.0.html) if you prefer.

Some icons used by this project is from [Icons8](https://icons8.com/), licensed under [Creative Commons Attribution-NoDerivs 3.0 Unported](https://creativecommons.org/licenses/by-nd/3.0/).