////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#ifndef _SSH_SFTPPROTOCOL_H_
#define _SSH_SFTPPROTOCOL_H_
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    SFTP: files over a channel of SSH. This is version 3 of the protocol, which is what all use (draft-ietf-secsh-filexfer-02). The server is
        SftpServer in Source/Apps/SshServ, the client is SftpClient.h.

    A message is its length, its type, and what belongs to that. Every request has a number, and gets one answer with that number.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "../Application/API.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#define SFTP_VERSION			3

//Requests:
#define SFTP_INIT				1
#define SFTP_OPEN				3
#define SFTP_CLOSE				4
#define SFTP_READ				5
#define SFTP_WRITE				6
#define SFTP_LSTAT				7
#define SFTP_FSTAT				8
#define SFTP_SETSTAT			9
#define SFTP_FSETSTAT			10
#define SFTP_OPENDIR			11
#define SFTP_READDIR			12
#define SFTP_REMOVE				13
#define SFTP_MKDIR				14
#define SFTP_RMDIR				15
#define SFTP_REALPATH			16
#define SFTP_STAT				17
#define SFTP_RENAME				18
#define SFTP_EXTENDED			200

//Answers:
#define SFTP_ANSWER_VERSION		2
#define SFTP_STATUS				101
#define SFTP_HANDLE				102
#define SFTP_DATA				103
#define SFTP_NAME				104
#define SFTP_ATTRS				105
#define SFTP_EXTENDED_REPLY		201

//Of SFTP_STATUS:
#define SFTP_STATUS_OK			0
#define SFTP_STATUS_EOF			1
#define SFTP_STATUS_NO_FILE		2
#define SFTP_STATUS_DENIED		3
#define SFTP_STATUS_FAILURE		4
#define SFTP_STATUS_BAD_MESSAGE	5
#define SFTP_STATUS_UNSUPPORTED	8

//How to open a file:
#define SFTP_OPEN_READ			0x01
#define SFTP_OPEN_WRITE			0x02
#define SFTP_OPEN_APPEND		0x04
#define SFTP_OPEN_CREATE		0x08
#define SFTP_OPEN_TRUNCATE		0x10
#define SFTP_OPEN_NEW			0x20	//Fails if it exists.

//Which attributes there are:
#define SFTP_ATTR_SIZE			0x01
#define SFTP_ATTR_OWNER			0x02
#define SFTP_ATTR_MODE			0x04
#define SFTP_ATTR_TIME			0x08
#define SFTP_ATTR_EXTENDED		0x80000000u

//What kind of thing it is, a part of the mode:
#define SFTP_MODE_KIND			0170000
#define SFTP_MODE_DIRECTORY		0040000
#define SFTP_MODE_FILE			0100000
#define SFTP_MODE_LINK			0120000

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
//Files of TediOS have local times, and SFTP has the seconds since 1970 in UTC.
namespace SftpTime {
	uint ToUnix(Preferences *pPreferences, const SYSFILETIME *pTime);	//0 if there is none.
	void FromUnix(Preferences *pPreferences, uint uTime, SYSFILETIME *pOut);
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
#endif
