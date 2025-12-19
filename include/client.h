#ifndef CLIENT_H
#define CLIENT_H

void signal_handler(int sig);
void cleanup();
void *receive_messages(void *arg);
void *send_messages(void *arg);

#endif

