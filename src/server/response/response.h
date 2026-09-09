// SPDX-FileCopyrightText: 2025 Phillip Choi for Hardkernel
// SPDX-License-Identifier: Apache-2.0

#ifndef __RESPONSE_H__
# define __RESPONSE_H__

# include "command.h"
# include "../common.h"
# include "../player/player.h"
# include "../client/client.h"
# include "../send/send.h"
# include "../server/server.h"
# include "../stream/stream.h"
# include "../utils/fd_set.h"
# include "../utils/queue.h"

# define RESEND_COUNT 3

void*   run_response(void* data);

#endif /* __RESPONSE_H__ */
