#include <errno.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <sys/socket.h>
#include "../../include/client_handler.h"
#include "../../include/common.h"
#include "../../include/database.h"
#include "../../include/utils.h"

/* Додання клієнта */
void add_client(client_t *cl) {
  pthread_mutex_lock(&clients_mutex);
  for (int i = 0; i < MAX_CLIENTS; i++)
    if (!clients[i]) {
      clients[i] = cl;
      break;
    }

  pthread_mutex_unlock(&clients_mutex);
}

/* Видалення клієнта */
void remove_client(int uid) {
  pthread_mutex_lock(&clients_mutex);
  for (int i = 0; i < MAX_CLIENTS; i++)
    if (clients[i])
      if (clients[i]->uid == uid) {
        clients[i] = NULL;
        break;
      }

  pthread_mutex_unlock(&clients_mutex);
}

/* Відправка всім (включаючи відправника) */
void broadcast_message(char *message, int sender_uid) {
  pthread_mutex_lock(&clients_mutex);
  for (int i = 0; i < MAX_CLIENTS; i++)
    if (clients[i] && clients[i]->is_online) 
      if (send(clients[i]->sockfd, message, strlen(message), 0) < 0)
        perror("Помилка відправки");

  pthread_mutex_unlock(&clients_mutex);
}

/* Список онлайн користувачів */
void send_active_clients(int sockfd) {
  char buffer[BUFFER_SIZE] = ">>> Онлайн користувачі:\n";
  pthread_mutex_lock(&clients_mutex);

  for (int i = 0; i < MAX_CLIENTS; i++)
    if (clients[i] && clients[i]->is_online) {
       char line[200];
       snprintf(line, sizeof(line), "    %s (%s)\n", clients[i]->username,
               clients[i]->username);
       strcat(buffer, line);
    }

  pthread_mutex_unlock(&clients_mutex);

  send(sockfd, buffer, strlen(buffer), 0);
}

/* Приватне повідомлення */
void send_private_message(char *message, int sender_uid, const char *receiver_username) {
  pthread_mutex_lock(&clients_mutex);
  int found = 0;

  for (int i = 0; i < MAX_CLIENTS; i++)
    if (clients[i] && clients[i]->is_online)
      if (strcmp(clients[i]->username, receiver_username) == 0) {
        if (send(clients[i]->sockfd, message, strlen(message), 0) >= 0) 
          found = 1;
        
        break;
      }

  /* Формуввання повідомлень */ 
  const char *msg_unsended = ">>> Повідомлення відправлено\n";
  const char *user_offline = ">>> Користувач не в мережі\n";

  /* Відправка підтвердження відправнику */ 
  for (int i = 0; i < MAX_CLIENTS; i++)
    if (clients[i] && clients[i]->uid == sender_uid) {
      if (found)
        send(clients[i]->sockfd, msg_unsended, strlen(msg_unsended), 0);
      else
        send(clients[i]->sockfd, user_offline, strlen(user_offline), 0);

      break;
    }

  pthread_mutex_unlock(&clients_mutex);
}

/* Обробка клієнта */
void *handle_client(void *arg) {
  char buffer[BUFFER_SIZE];
  int leave_flag = 0;

  client_t *cli = (client_t *)arg;
  cli->is_online = 0;

  /* Повідолмення */
  const char *lr_msg     = "LOGIN або REGISTER?\n";
  const char *usr_n      = "Username: ";
  const char *usr_p      = "Password: ";
  const char *usr_e      = "Email: ";
  const char *reg_true   = "Реєстрація успішна!\n";
  const char *reg_false  = "Помилка реєстрації\n";
  const char *incorr     = "Невірний логін або пароль\n";

  /* Авторизація */
  send(cli->sockfd, lr_msg, strlen(lr_msg), 0);

  bzero(buffer, BUFFER_SIZE);
  recv(cli->sockfd, buffer, BUFFER_SIZE, 0);
  buffer[strcspn(buffer, "\n")] = 0;

  if (strcmp(buffer, "REGISTER") == 0 || strcmp(buffer, "r") == 0) {
    char username[NAME_LEN], password[PSSWD_LEN], email[EMAIL_LEN];

    send(cli->sockfd, usr_n, strlen(usr_n), 0);
    bzero(username, NAME_LEN);
    recv(cli->sockfd, username, NAME_LEN, 0);
    username[strcspn(username, "\n")] = 0;

    send(cli->sockfd, usr_p, strlen(usr_p), 0);
    bzero(password, PSSWD_LEN);
    recv(cli->sockfd, password, PSSWD_LEN, 0);
    password[strcspn(password, "\n")] = 0;

    send(cli->sockfd, usr_e, strlen(usr_e), 0);
    bzero(email, EMAIL_LEN);
    recv(cli->sockfd, email, EMAIL_LEN, 0);
    email[strcspn(email, "\n")] = 0;

    int user_id = register_user(username, password, email);
    if (user_id > 0) {
       send(cli->sockfd, reg_true, strlen(reg_true), 0);
    } else {
       send(cli->sockfd, reg_false, strlen(reg_false), 0);
    }

  } else {
      char username[NAME_LEN], password[PSSWD_LEN];

      send(cli->sockfd, usr_n, strlen(usr_n), 0);
      bzero(password, NAME_LEN);
      recv(cli->sockfd, username, NAME_LEN, 0);
      username[strcspn(username, "\n")] = 0;

      send(cli->sockfd, usr_p, strlen(usr_p), 0);
      bzero(password, PSSWD_LEN);
      recv(cli->sockfd, password, PSSWD_LEN, 0);
      password[strcspn(password, "\n")] = 0;

      int user_id;
      if (authenticate_user(username, password, &user_id)) {
        cli->user_id = user_id;
        strcpy(cli->username, username);
        cli->is_online = 1;

        char welcome[200];
        snprintf(welcome, sizeof(welcome), "Вітаємо, %s!\n", username);
        send(cli->sockfd, welcome, strlen(welcome), 0);

        snprintf(buffer, BUFFER_SIZE, ">>> %s приєднався до чату\n", username);
        printf("%s", buffer);
        broadcast_message(buffer, cli->uid);
      } else {
          send(cli->sockfd, incorr, strlen(incorr), 0);
          leave_flag = 1;
      }
  }

  bzero(buffer, BUFFER_SIZE);

  /* Основний цикл */
  for (; !leave_flag && cli->is_online; ) {
     int receive = recv(cli->sockfd, buffer, BUFFER_SIZE, 0);
     if (receive > 0) {
      buffer[strcspn(buffer, "\n")] = 0;

      if (strlen(buffer) > 0) {
        if (strcmp(buffer, "/users") == 0) {
          send_active_clients(cli->sockfd);

        } else if (strncmp(buffer, "/search ", 8) == 0) {
            search_users(cli->sockfd, buffer + 8);

        } else if (strncmp(buffer, "/msg ", 5) == 0) {
            /* Формат: /msg username повідомлення */
            char *space = strchr(buffer + 5, ' ');
            if (space) {
              *space = '\0';
              char *receiver = buffer + 5;
              char *msg_text = space + 1;

              int receiver_id = get_user_id(receiver);

              if (receiver_id > 0) {
                char message[BUFFER_SIZE + 200];
                sprintf(message, "[Приавтно від %s]: %s\n", cli->username, msg_text);

                send_private_message(message, cli->uid, receiver);

                int msg_id = save_message(cli->user_id, receiver_id, msg_text, 0);
                if (msg_id > 1) {
                  create_read_status_private(msg_id, receiver_id);
                  mark_message_read(msg_id, receiver_id);
                }

              } else {
                  const char *usr_unfound = ">>> Користувач не знайдений\n";
                  send(cli->sockfd, usr_unfound, strlen(usr_unfound), 0);
              }
            } else {
                const char *private_msg = ">>> Формат: /msg username повідомлення\n";
                send(cli->sockfd, private_msg, strlen(private_msg), 0);
            }

        } else if (strcmp(buffer, "/history") == 0) {
            char history[BUFFER_SIZE * 2];
            get_message_history(cli->user_id, history, 20);
            send(cli->sockfd, history, strlen(history), 0);

        } else if (strcmp(buffer, "/help") == 0 || strcmp(buffer, "/h") == 0) {
            const char *help_txt = print_commands();
            send(cli->sockfd, help_txt, strlen(help_txt), 0);

        } else if (strcmp(buffer, "/quit") == 0 || strcmp(buffer, "/q") == 0) {
            leave_flag = 1;
            logout_user(cli->user_id);
        } else {
            char message[BUFFER_SIZE + 200];
            snprintf(message, sizeof(message), "[%s]: %s\n", cli->username, buffer);
            broadcast_message(message, cli->uid);

            int msg_id = save_message(cli->user_id, 0, buffer, 1);

            if (msg_id > 0) {
              char user_id_str[12];
              snprintf(user_id_str, sizeof(user_id_str), "%d", cli->user_id);

              /* Дістаємо всіх користувачів, крім відправника */
              PGresult *res = PQexecParams(db_conn, "SELECT id FROM users WHERE id != $1",
              1, NULL, (const char*[]){user_id_str}, NULL, NULL, 0);

                if (PQresultStatus(res) == PGRES_TUPLES_OK) {
                  int rows = PQntuples(res);

                    pthread_mutex_lock(&clients_mutex);

                    for (int i = 0; i < rows; i++) {
                       int user_id = atoi(PQgetvalue(res, i, 0));
                       bool read_status = false;

                        /* Перевіряємо, чи користувач онлайн */
                        for (int j = 0; j < MAX_CLIENTS; j++) {
                           if (clients[j] && clients[j]->is_online && clients[j]->user_id == user_id) {
                             read_status = true;
                             break;
                            }

                        }

                        create_read_status_group(msg_id, user_id, read_status);
                    }

                    pthread_mutex_unlock(&clients_mutex);
                }

                PQclear(res);
            }

            printf("%s", message);
        }

      }

    } else if (receive == 0) {
        printf(">>> Клієнт %s закрив з'єднання\n", cli->username);
        logout_user(cli->user_id);
        leave_flag = 1;
    } else {
      if (errno == ECONNRESET || errno == EPIPE)
        printf(">>> Клієнт %s раптово відключився\n", cli->username);
      else
        perror(">>> Помилка recv");

      logout_user(cli->user_id);
      leave_flag = 1;
    }

    bzero(buffer, BUFFER_SIZE);
  }

  if (cli->is_online) {
    snprintf(buffer, BUFFER_SIZE, ">>> %s покинув чат\n", cli->username);
    printf("%s", buffer);
    broadcast_message(buffer, cli->uid);
  }

  shutdown(cli->sockfd, SHUT_RDWR);
  close(cli->sockfd);
  remove_client(cli->uid);
  free(cli);
  pthread_detach(pthread_self());

  return NULL;
}
