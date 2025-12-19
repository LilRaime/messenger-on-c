#include <errno.h>
#include <signal.h>
#include <string.h>
#include <strings.h>
#include <unistd.h>
#include "../../include/common.h"
#include "../../include/client.h"
#include "../../include/utils.h"

volatile sig_atomic_t leave_flag = 0;
int sockfd = 0;

/* Обробник сигналу */
void signal_handler(int sig) {
    leave_flag = 1;
    /* Примусово закрити stdin щоб розблокувати fgets */
    close(STDIN_FILENO);
}

/* Коректне закриття при Ctrl+C */
void cleanup() {
    if (sockfd > 0) {
      send(sockfd, "/quit", 5, MSG_NOSIGNAL);
      close(sockfd);
    }
}

/* Потік для отримання повідомлень */
void *receive_messages(void *arg) {
    char message[BUFFER_SIZE] = {};
    for (;;) {
        if (leave_flag)
          break;
        
        bzero(message, BUFFER_SIZE);

        int receive = recv(sockfd, message, BUFFER_SIZE, 0);
        
        /* Timeout - перевірити flag */
        if (receive < 0 && (errno == EAGAIN || errno == EWOULDBLOCK))
          continue;
        
        if (receive > 0) {
           message[receive] = '\0';
           printf("%s", message);
           str_overwrite_stdout();
        } else if(receive == 0) {
           break;
        }
        memset(message, 0, sizeof(message));
    }
    return NULL;
}

/* Потік для відправки повідомлень */
void *send_messages(void *arg) {
    char message[BUFFER_SIZE] = {};
    
    for (;;) {
        if (leave_flag) 
          break;
        
        str_overwrite_stdout();
        
        /* fgets може блокуватись, але signal_handler закриє stdin */
        if (fgets(message, BUFFER_SIZE, stdin) == NULL) {
          if (leave_flag)
            break;

          continue;
        }
        
        str_trim_lf(message, BUFFER_SIZE);
        
        if (strcmp(message, "/quit") == 0 || strcmp(message, "/q") == 0) {
           send(sockfd, message, strlen(message), MSG_NOSIGNAL);
           leave_flag = 1;
           break;
        } else if (strlen(message) > 0) {
           send(sockfd, message, strlen(message), MSG_NOSIGNAL);
        }
        
        bzero(message, BUFFER_SIZE);
    }
    return NULL;
}

int main() {
    struct sockaddr_in server_addr;
    char buffer[BUFFER_SIZE];
    
    /* Встановлення обробник сігналів */
    signal(SIGINT, signal_handler);
    atexit(cleanup);

    /* Створення сокета */
    sockfd = socket(AF_INET, SOCK_STREAM, 0);
    if (sockfd == -1) {
      perror("Помилка створення сокета");
      return 1;
    }

    /* Встановлення timeout для recv (1 секунда) */
    struct timeval  tv;
    tv.tv_sec       = 1;
    tv.tv_usec      = 0;
    setsockopt(sockfd, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof(tv));
    
    server_addr.sin_family       = AF_INET;
    server_addr.sin_addr.s_addr  = inet_addr(SERVER_IP);
    server_addr.sin_port         = htons(PORT);
    
    /* Підключення до сервера */
    int err = connect(sockfd, (struct sockaddr*)&server_addr, sizeof(server_addr));
    if (err == -1) {
      perror("Помилка підключення");
      return 1;
    }
    
    printf("\n=== Месенджер ===\n\n");
    
    /* Запит LOGIN/REGISTER */
    recv(sockfd, buffer, BUFFER_SIZE, 0);
    printf("%s", buffer);
    
    /* Відправлення вибіру */
    char choice[20];
    if (fgets(choice, 20, stdin) == NULL) {
      return 1;
    }
    send(sockfd, choice, strlen(choice), 0);
    
    /* Процес авторизації/реєстрації */
    for (;;) {
        if (leave_flag) {
          printf("\n\n>>> Переривання. Вихід...\n");
          close(sockfd);
          return 1;
        }

        bzero(buffer, BUFFER_SIZE);
        int received = recv(sockfd, buffer, BUFFER_SIZE, 0);

        if (received < 0 && (errno == EAGAIN || errno == EWOULDBLOCK))
          continue;
        
        if (received <= 0)
          break;
 
        buffer[received] = '\0';
        printf("%s", buffer);
        
        const char *usr_msg    = "Username:";
        const char *psswd_msg  = "Password:";
        const char *email_msg  = "Email:";

        /* Якщо це запит введення */
        if (strncmp(buffer, usr_msg, strlen(usr_msg)) == 0 || 
            strncmp(buffer, psswd_msg, strlen(psswd_msg)) == 0 || 
            strncmp(buffer, email_msg, strlen(email_msg)) == 0 || 
            strstr(buffer, "LOGIN або REGISTER")) {

            char input[BUFFER_SIZE];
            if (fgets(input, BUFFER_SIZE, stdin) == NULL)
              break;
            send(sockfd, input, strlen(input), 0);

        } else {
        if (strstr(buffer, "Вітаємо")) 
          break;

        /* РЕЄСТРАЦІЯ УСПІШНА — не виходимо з циклу! */
        if (strstr(buffer, "Реєстрація успішна")) {
            printf(">>> Тепер увійдіть, використовуючи ваші дані.\n");
            close(sockfd);
            return main();
        }

        /* ПОМИЛКА */
        if (strstr(buffer, "Помилка") || strstr(buffer, "Невірний")) {
            printf("\nСпробуйте ще раз або перевірте дані.\n");
            continue;
        }

      }

    }
    
    if (leave_flag) {
      close(sockfd);
      return 0;
    }
    
    printf("%s", print_commands());
    
    pthread_t send_thread, receive_thread;
    
    if (pthread_create(&receive_thread, NULL, receive_messages, NULL) != 0) {
      perror("Помилка створення потоку прийому");
      return 1;
    }
    
    if (pthread_create(&send_thread, NULL, send_messages, NULL) != 0) {
      perror("Помилка створення потоку відправки");
      return 1;
    }
    
    /* Чекати завершення потоків */
    pthread_join(send_thread, NULL);
    pthread_join(receive_thread, NULL);
    
    close(sockfd);
    printf("\n>>> Програма завершена\n");
    
    return 0;
}
