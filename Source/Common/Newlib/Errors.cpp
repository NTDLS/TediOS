////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/*
    The errors of TediOS as errno.
*/
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

#include "Platform.h"

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

static int ToErrno(uint uError)
{
	switch(uError)
	{
		case SFSERROR_NO_DISK:
		case SFSERROR_NOT_FOUND:
		case SFSERROR_PATH_NOT_FOUND:
			return ENOENT;
		case SFSERROR_INVALID_NAME:
			return EINVAL;
		case SFSERROR_EXISTS:
			return EEXIST;
		case SFSERROR_IS_DIRECTORY:
			return EISDIR;
		case SFSERROR_NOT_DIRECTORY:
			return ENOTDIR;
		case SFSERROR_NOT_EMPTY:
			return ENOTEMPTY;
		case SFSERROR_IN_USE:
			return EBUSY;
		case SFSERROR_READ_ONLY:
			return EROFS;
		case SFSERROR_DISK_FULL:
			return ENOSPC;
		case SFSERROR_TOO_MANY_FILES:
			return ENFILE;
		case SFSERROR_NOT_SAME_DISK:
			return EXDEV;
		case SFSERROR_INTO_ITSELF:
		case SFSERROR_INVALID_PARAMETER:
			return EINVAL;
		case SFSERROR_NO_DISC:
			return ENXIO;
		case SFSERROR_NOT_SUPPORTED:
			return ENOTSUP;
		case SFSERROR_NO_MEMORY:
			return ENOMEM;
		case SFSERROR_LOCKED:
			return EAGAIN;
		case SFSERROR_TOO_MANY_LOCKS:
			return ENOLCK;
		default:
			return EIO;
	}
}

int Newlib::Fail(int iError)
{
	errno = iError;
	return -1;
}

int Newlib::FailFile(void)
{
	return Fail(ToErrno(FileSystem::LastError()));
}
