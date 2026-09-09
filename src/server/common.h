// SPDX-FileCopyrightText: 2026 Phillip Choi for Hardkernel
// SPDX-License-Identifier: Apache-2.0

#ifndef __COMMON_H__
# define __COMMON_H__

#include <assert.h>
#include <ctype.h>
#include <dlfcn.h>
#include <errno.h>
#include <fcntl.h>
#include <netinet/in.h>
#include <pthread.h>
#include <signal.h>
#include <stdarg.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/select.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/time.h>
#include <sys/types.h>
#include <sys/un.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

# define BUFFER_SIZE 256
# define MAX_FILENUM 128
# define SECOND 1000000000L
# define MSECOND 100000000L

#endif /* __COMMON_H__ */
