// SPDX-FileCopyrightText: 2026 Phillip Choi for Hardkernel
// SPDX-License-Identifier: Apache-2.0

#ifndef __COMMAND_H__
# define __COMMAND_H__

# include "../common.h"
# include "../player/player.h"
# include "../../message/message.pb-c.h"

typedef struct s_player t_player;
typedef char*   (*OP_CMD)(Status*, t_player*);

void init_cmd_array(OP_CMD* cmd_array);

#endif /* __COMMON_H__ */

