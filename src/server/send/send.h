// SPDX-FileCopyrightText: 2025 Phillip Choi for Hardkernel
// SPDX-License-Identifier: Apache-2.0

#ifndef __SEND_H__
# define __SEND_H__

# include "../common.h"
# include "../utils/logger.h"
# include "../utils/queue.h"
# include "../client/client.h"

typedef struct s_client_pool    t_client_pool;
typedef struct s_node           t_node;
typedef struct s_player         t_player;

bool    send_notify_message(int client_fd, char* msg, int msg_idx,
                                Status status, CmdType type, Cmd cmd);
bool    send_broadcast_message(t_client_pool* client_pool, char* msg,
                                   int msg_idx, Status status, Cmd cmd);

#endif /* __SEND_H__ */

