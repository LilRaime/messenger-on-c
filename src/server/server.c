#include <signal.h>
#include "../../include/common.h"
#include "../../include/utils.h"
#include "../../include/database.h"
#include "../../include/client_handler.h"

client_t *clients[MAX_CLIENTS];
pthread_mutex_t clients_mutex = PTHREAD_MUTEX_INITIALIZER;
static int uid = 10;

int main() {

    signal(SIGPIPE, SIG_IGN);

    int                 server_sock, client_sock;
    struct sockaddr_in  server_addr, client_addr;
    pthread_t           tid;
    
    /* Підключення до БД */
    const char *conninfo = "host=localhost dbname=messenger_db user=postgres password=1234";
    db_conn = db_connect(conninfo);
    if (!db_conn) 
      return EXIT_FAILURE;
    
    /* Ініціалізація масиву клієнтів */
    for (int i = 0; i < MAX_CLIENTS; i++) 
       clients[i] = NULL;
    
    
    /* Створення сокета */
    server_sock = socket(AF_INET, SOCK_STREAM, 0);
    if (server_sock == -1) {
      perror("Помилка створення сокета");
      db_disconnect();
      return 1;
    }
    
    int opt = 1;
    if (setsockopt(server_sock, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt)) < 0) {
      perror("Помилка налаштування сокета");
      close(server_sock);
      db_disconnect();
      return 0;
    }
    
    server_addr.sin_family       = AF_INET;
    server_addr.sin_addr.s_addr  = INADDR_ANY;
    server_addr.sin_port         = htons(PORT);
    
    if (bind(server_sock, (struct sockaddr*)&server_addr, sizeof(server_addr)) < 0) {
      perror("Помилка прив'язки");
      close(server_sock);
      db_disconnect();
      return 1;
    }
    
    if (listen(server_sock, 10) < 0) {
      perror("Помилка прослуховування");
      close(server_sock);
      db_disconnect();
      return 1;
    }
    
    printf("=== Сервер месенджера запущено на порту %d ===\n", PORT);
    
    for (;;) {
       socklen_t client_len = sizeof(client_addr);
       client_sock = accept(server_sock, (struct sockaddr*)&client_addr, &client_len);
       
       if (client_sock < 0) {
          perror("Помилка прийняття з'єднання");
          continue;
       }
       
       /* Перевірка кількості клієнтів */
       int client_count = 0;
       pthread_mutex_lock(&clients_mutex);
       for (int i = 0; i < MAX_CLIENTS; i++) 
         if (clients[i]) 
            client_count++;
        
       pthread_mutex_unlock(&clients_mutex);
        
       if (client_count >= MAX_CLIENTS) {
         printf("Максимальна кількість клієнтів досягнута. З'єднання відхилено.\n");
         close(client_sock);
         continue;
       }
        
       /* Налаштування клієнта */
       client_t *cli = (client_t *)malloc(sizeof(client_t));
       cli->address = client_addr;
       cli->sockfd = client_sock;
       cli->uid = uid++;
       
       /* Додати клієнта та створити потік */
       add_client(cli);
       pthread_create(&tid, NULL, &handle_client, (void*)cli);
       
       sleep(1);
    }
    
    close(server_sock);
    db_disconnect();
    return 0;
}
