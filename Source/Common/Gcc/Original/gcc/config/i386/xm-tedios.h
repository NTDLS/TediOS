/* Configuration for GCC running in TediOS.
   Copyright (C) 2025 Free Software Foundation, Inc.

This file is part of GCC.

GCC is free software; you can redistribute it and/or modify it under
the terms of the GNU General Public License as published by the Free
Software Foundation; either version 3, or (at your option) any later
version.

GCC is distributed in the hope that it will be useful, but WITHOUT ANY
WARRANTY; without even the implied warranty of MERCHANTABILITY or
FITNESS FOR A PARTICULAR PURPOSE.  See the GNU General Public License
for more details.

You should have received a copy of the GNU General Public License
along with GCC; see the file COPYING3.  If not see
<http://www.gnu.org/licenses/>.  */

#define HOST_EXECUTABLE_SUFFIX ".bxe"

/* A path has a drive, like "C:/System".  */
#define PATH_SEPARATOR ';'

/* Its files are on the disk that it is on itself, which does not have to be
   the current one: "C:" is the root of the system.  */
#define GCC_DRIVER_HOST_INITIALIZATION					\
  do									\
    {									\
      const char *path = decoded_options[0].arg;					\
      if (path && ISALPHA (path[0]) && path[1] == ':')			\
	{								\
	  char root[3] = { path[0], ':', 0 };				\
	  target_system_root = xstrdup (root);				\
	  target_system_root_changed = 1;				\
	}								\
    }									\
  while (0)
