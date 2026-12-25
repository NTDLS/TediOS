////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _API_H_
#define _API_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    Everything the kernel offers to an application. These are thin wrappers around the system calls in "Common/SysCall.H".
    Each part has its own header and source in the directory API, this includes all of them. What the application has one
        of, like the console or the keyboard, is a namespace: Console::PutS(), Keyboard::GetKey(). What it opens is
        a class to make an object of, which closes it when destroyed: File, SerialPort, TcpConnection, TcpListener
        and UdpSocket. There are no global objects: the heap is hidden in Heap.cpp, behind malloc() and free().
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "API/SystemCall.h"
#include "API/Threads.h"
#include "API/Mutex.h"
#include "API/MutexGuard.h"
#include "API/Event.h"
#include "API/Heap.h"
#include "API/Console.h"
#include "API/Graphics.h"
#include "API/Desktop.h"
#include "API/DriveServer.h"
#include "API/RemoteScreen.h"
#include "API/FormSurface.h"
#include "API/Keyboard.h"
#include "API/Mouse.h"
#include "API/SerialPort.h"
#include "API/Network.h"
#include "API/TcpConnection.h"
#include "API/TcpListener.h"
#include "API/UdpSocket.h"
#include "API/Time.h"
#include "API/ATADisks.h"
#include "API/FileSystem.h"
#include "API/File.h"
#include "API/Applications.h"
#include "API/HostedConsole.h"
#include "API/PipedProcess.h"
#include "API/ProcessDebugger.h"
#include "API/Clipboard.h"
#include "API/Sound.h"
#include "API/TextInput.h"
#include "API/Pager.h"
#include "API/System.h"
#include "API/AppSettings.h"
#include "API/Preferences.h"
#include "API/SettingsFile.h"
#include "API/Theme.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
