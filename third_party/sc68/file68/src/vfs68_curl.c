/*
 * @file    istream68_curl.c
 * @brief   implements istream68 VFS for cURL
 * @author  http://sourceforge.net/users/benjihan
 *
 * Copyright (c) 1998-2016 Benjamin Gerard
 *
 * This program is free software: you can redistribute it and/or
 * modify it under the terms of the GNU General Public License as
 * published by the Free Software Foundation, either version 3 of the
 * License, or (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful, but
 * WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
 * General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program.
 *
 * If not, see <http://www.gnu.org/licenses/>.
 *
 */

#ifdef HAVE_CONFIG_H
# include "config.h"
#endif
#include "file68_private.h"
#include "file68_api.h"
#include "file68_vfs_curl.h"
#include "file68_msg.h"

/* Define this if you want CURL support. */

/* vfs curl must not be include in this package. Anyway the creation
 * still exist but it always returns error.
 */

#include "file68_vfs_curl.h"
#include "file68_vfs_def.h"

int vfs68_curl_init(void) { return 0; }
void vfs68_curl_shutdown(void) {}

