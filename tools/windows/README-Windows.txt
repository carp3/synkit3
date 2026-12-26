synkit3 for Windows
===================

Everything is in this folder: compiler, Qt's headers and Python. Nothing gets installed in Windows, and setup needs no internet.
You need 64 bit Windows 10 or 11 and 4 GB of free space.

1. Unpack the zip into a folder with a short path, for example C:\synkit3.
2. Double-click setup.cmd. It takes a few minutes, once. If you have a SYNC 3 firmware package (NU5T-14G381-AE or -AD, as .tar.gz,
   .zip or folder), drag it onto setup.cmd instead: then apps can also read the car's signals by name.
   If Windows shows "Windows protected your PC": More info, Run anyway. The programs are not signed.
   At the end it asks whether synkit shall work in every folder (it adds the folder bin to your PATH).
3. Open a new command window in the folder where you keep your projects and type:

     synkit new qml my-app
     synkit run my-app

   "run" needs the emulator synemu3 (https://github.com/carp3/synemu3), started and showing the home screen.
   "synkit build" and "synkit package" work without it. On a slow computer choose synemu3's Lite mode.

If you did not want synkit in your PATH, use "command window.cmd" here. The guides are in the folder docs, and in README.md.

To move to a newer version, unpack it into a new folder and run its setup.cmd. Your apps are your own folders; keep them
outside of this one. To remove synkit3, type
synkit path --remove and delete the folder.

synkit3 is an independent hobby project, not affiliated with, endorsed by or sponsored by Ford or QNX. It contains no files of
theirs. Use only firmware you have a right to use, and do not pass on the folder out. More in docs\legal.md.
