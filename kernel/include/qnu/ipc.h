#ifndef QNU_IPC_H
#define QNU_IPC_H

#include <qnu/types.h>

#define IPC_MAX_QUEUES 16
#define IPC_QUEUE_CAP  16
#define IPC_MSG_MAX    128

void ipc_init(void);
i32 ipc_create(void);
i32 ipc_close(i32 qid);
i32 ipc_send(i32 qid, const void *data, usize len);
i32 ipc_recv(i32 qid, void *out, usize max_len);

#endif
