# TediOS

TedioOS (pronounced tedious, because it was a pain in the a$$ to write taking me over 26 years), is a hybrid GUI/console-based operating system that is so simple that you can literally read the source-code, in its entirety, inside of a few hours.

## History Lesson 📜
Originally designed to reverse SHA1 hashes on bare metal instead of dealing with OS overhead, turns out that Microsoft's pre-emptive scheduling was better than I had anticipated. ¯\(ツ)/¯

__It now serves as:__
- An excellent academic study from bootloader-to-desktop implementation.
- One hell of a good base for a secure OS since there are literally zero dependencies to worry about.
- A good base for embedded systems for IoT devices.
- It’s just stupidly lightweight, only requiring 4MB of RAM and boots to the console in less than 1 second (that’s a use-case, right?)
- Just good fun for those of us with a proper fixation.

## Building 🔨
Want to compile it yourself? Just grab the [Compilers and Linkers](https://networkdls.com/File/Entity/tedios/compilers-and-linkers.zip) and extract them to `C:\OCAL`, then all of the build scripts will work.

## Apps and Making Changes 😎
We used Qwen to generate a ton of documentation for anyone that wants to make changes, write apps, or just peruse the API. So be sure to check out the [documentation](https://github.com/NTDLS/TediOS/tree/main/Documentation).

## A note about the releases
The full release notes are available at [NetworkDLS.com](https://networkdls.com/Entity/tedios/Releases) and I want to be forthcoming: I started on this project when I was 17 years old. I did not keep release notes, I did not know what MM.mm.pp version numbers meant. The whole project went in a hundred different directions; the version jumped to v55 back down to v1 (now under 0). The point being: I had to use some of the zipped archives of the project that I kept over the years to reconstruct the changelog, so it may appear wonky in places.

😧 Some of the archives are available from 2002-2008 at [vkernel.zip](https://networkdls.com/File/Entity/tedios/vkernel.zip) and [xkernel.zip](https://networkdls.com/File/Entity/tedios/xkernel.zip).
