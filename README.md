# TediOS

TediOS (pronounced tedious, because it was a pain in the a$$ to write taking me over 26 years), is a 64bit hybrid GUI/console-based operating system that is so simple that you can literally read the source-code, in its entirety, inside of a few hours.

__Desktop Environment__

<img width="1018" height="763" alt="Screenshot 2026-12-19 020331" src="https://github.com/user-attachments/assets/6ab6b773-37b3-4547-a7ee-7b050d0b56cc" />

(more screenshots below)

## History Lesson 📜
Originally designed to reverse SHA1 hashes on bare metal instead of dealing with OS overhead, turns out that Microsoft's pre-emptive scheduling was better than I had anticipated. ¯\\(ツ)/¯

__It now serves as:__
- An excellent academic study from bootloader-to-desktop implementation.
- One hell of a good base for a secure OS since there are literally zero dependencies to worry about.
- A good base for embedded systems for IoT devices.
- It’s just stupidly lightweight, only requiring 4MB of RAM and boots to the console in less than 1 second (that’s a use-case, right?)
- Just good fun for those of us with a proper fixation.

## Building 🔨
Want to compile it yourself? Just grab the [Compilers and Linkers](https://networkdls.com/File/Entity/tedios/tosbuildtools.zip) and extract them to `C:\tOSBuildTools`, then all of the build scripts will work.

## Apps and Making Changes 😎
We used Qwen to generate a ton of documentation for anyone that wants to make changes, write apps, or just peruse the API. So be sure to check out the [documentation](https://github.com/NTDLS/TediOS/tree/main/Documentation).

## A note about the releases
The full release notes are available at [NetworkDLS.com](https://networkdls.com/Entity/tedios/Releases) and I want to be forthcoming: I started on this project when I was 17 years old. I did not keep release notes, I did not know what MM.mm.pp version numbers meant. The whole project went in a hundred different directions; the version jumped to v55 back down to v1 (now under 0). The point being: I had to use some of the zipped archives of the project that I kept over the years to reconstruct the changelog, so it may appear wonky in places.

😧 Some of the archives are available from 2002-2008 at [vkernel.zip](https://networkdls.com/File/Entity/tedios/vkernel.zip) and [xkernel.zip](https://networkdls.com/File/Entity/tedios/xkernel.zip).

## Screenshots

### Console
<img width="642" height="401" alt="Screenshot 2026-12-19 020523" src="https://github.com/user-attachments/assets/8f2a8aba-5abf-45a6-9573-bb4bdec8f2fb" />

### Video Test
<img width="1017" height="761" alt="Screenshot 2026-12-19 020605" src="https://github.com/user-attachments/assets/4377dae5-316a-4740-b1a5-c20fd11dc04f" />

### Picture Viewer
<img width="1020" height="765" alt="image" src="https://github.com/user-attachments/assets/8d036a08-84e5-4f10-acf4-89396c2d34a7" />

### Disk Manager
<img width="638" height="399" alt="Screenshot 2026-12-19 020052" src="https://github.com/user-attachments/assets/c35ed2b4-279f-4bcb-ac9a-01121b58d293" />

### Explore (file manager)
<img width="1018" height="763" alt="Screenshot 2026-12-19 020331" src="https://github.com/user-attachments/assets/c7e80e0f-fc54-44d7-9b40-8b7e07393b03" />

### Console File Manager
<img width="1019" height="768" alt="Screenshot 2026-12-19 020912" src="https://github.com/user-attachments/assets/1ec4c866-a964-457b-8a4c-52574b23ee70" />

### Task Manager
<img width="764" height="550" alt="image" src="https://github.com/user-attachments/assets/0606a273-baad-41af-bbf0-8e4688b2833a" />
