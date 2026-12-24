/* Utilities to execute a program in a subprocess (possibly linked by pipes
   with other subprocesses), and wait for it.  TediOS specialization.
   Copyright (C) 1996-2025 Free Software Foundation, Inc.

This file is part of the libiberty library.
Libiberty is free software; you can redistribute it and/or
modify it under the terms of the GNU Library General Public
License as published by the Free Software Foundation; either
version 2 of the License, or (at your option) any later version.

Libiberty is distributed in the hope that it will be useful,
but WITHOUT ANY WARRANTY; without even the implied warranty of
MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
Library General Public License for more details.

You should have received a copy of the GNU Library General Public
License along with libiberty; see the file COPYING.LIB.  If not,
write to the Free Software Foundation, Inc., 51 Franklin Street - Fifth
Floor, Boston, MA 02110-1301, USA.  */

/* TediOS has no fork(), and a process gets 512 bytes of arguments.  So a
   process runs until its end when it is started, and longer arguments go to a
   file: everything that GCC starts reads "@file".  */

#include "config.h"
#include "libiberty.h"
#include "pex-common.h"

#include <stdio.h>
#include <errno.h>
#include <stdlib.h>
#include <string.h>
#include <fcntl.h>
#include <unistd.h>
#include <process.h>
#include <sys/stat.h>

static int pex_tedios_open_read (struct pex_obj *, const char *, int);
static int pex_tedios_open_write (struct pex_obj *, const char *, int, int);
static pid_t pex_tedios_exec_child (struct pex_obj *, int, const char *,
				    char * const *, char * const *,
				    int, int, int, int,
				    const char **, int *);
static int pex_tedios_close (struct pex_obj *, int);
static pid_t pex_tedios_wait (struct pex_obj *, pid_t, int *,
			      struct pex_time *, int, const char **, int *);

const struct pex_funcs funcs =
{
  pex_tedios_open_read,
  pex_tedios_open_write,
  pex_tedios_exec_child,
  pex_tedios_close,
  pex_tedios_wait,
  NULL, /* pipe */
  NULL, /* fdopenr */
  NULL, /* fdopenw */
  NULL  /* cleanup */
};

struct pex_obj *
pex_init (int flags, const char *pname, const char *tempbase)
{
  flags &= ~ PEX_USE_PIPES;
  return pex_init_common (flags, pname, tempbase, &funcs);
}

static int
pex_tedios_open_read (struct pex_obj *obj ATTRIBUTE_UNUSED, const char *name,
		      int binary ATTRIBUTE_UNUSED)
{
  return open (name, O_RDONLY);
}

static int
pex_tedios_open_write (struct pex_obj *obj ATTRIBUTE_UNUSED, const char *name,
		       int binary ATTRIBUTE_UNUSED, int append)
{
  return open (name, O_WRONLY | O_CREAT | (append ? O_APPEND : O_TRUNC),
	       S_IRUSR | S_IWUSR);
}

static int
pex_tedios_close (struct pex_obj *obj ATTRIBUTE_UNUSED, int fd)
{
  return close (fd);
}

/* Runs it with the arguments in a file.  */

static int
spawn_with_file (int flags, const char *executable, char * const * argv)
{
  char *name = make_temp_file (".rsp");
  char *option = concat ("@", name, NULL);
  char *file_argv[3];
  int code = -1;
  FILE *file = fopen (name, "w");

  if (file)
    {
      int failed = writeargv (argv + 1, file);
      if (fclose (file) == 0 && !failed)
	{
	  file_argv[0] = argv[0];
	  file_argv[1] = option;
	  file_argv[2] = NULL;
	  code = ((flags & PEX_SEARCH) ? spawnvp : spawnv)
	    (P_WAIT, executable, file_argv);
	}
    }
  int error = errno;
  unlink (name);
  free (name);
  free (option);
  errno = error;
  return code;
}

static pid_t
pex_tedios_exec_child (struct pex_obj *obj, int flags, const char *executable,
		       char * const * argv, char * const * env,
		       int in, int out, int errdes,
		       int toclose ATTRIBUTE_UNUSED, const char **errmsg,
		       int *err)
{
  int code;
  int *statuses;

  /* A process has the input and the output of the one that starts it.  */
  if (in != STDIN_FILE_NO || out != STDOUT_FILE_NO || errdes != STDERR_FILE_NO
      || env)
    {
      *err = ENOSYS;
      *errmsg = "spawn";
      return (pid_t) -1;
    }

  code = ((flags & PEX_SEARCH) ? spawnvp : spawnv) (P_WAIT, executable, argv);
  if (code == -1 && errno == E2BIG)
    code = spawn_with_file (flags, executable, argv);
  if (code == -1)
    {
      *err = errno;
      *errmsg = "spawn";
      return (pid_t) -1;
    }

  /* As wait() has it.  */
  statuses = (int *) obj->sysdep;
  statuses = XRESIZEVEC (int, statuses, obj->count + 1);
  statuses[obj->count] = code > 128 ? code - 128 : code << 8;
  obj->sysdep = (void *) statuses;
  return (pid_t) obj->count;
}

static pid_t
pex_tedios_wait (struct pex_obj *obj, pid_t pid, int *status,
		 struct pex_time *time, int done ATTRIBUTE_UNUSED,
		 const char **errmsg ATTRIBUTE_UNUSED,
		 int *err ATTRIBUTE_UNUSED)
{
  if (time != NULL)
    memset (time, 0, sizeof *time);
  *status = ((int *) obj->sysdep)[pid];
  return 0;
}
