#include <openssl/sha.h>
#include "../include/common.h"

/* Прибирає \n та \r */
void str_trim_lf(char *arr, int length) {
    if (!arr) 
      return;

    int i = strlen(arr) - 1;
    for (; i >= 0 && (arr[i] == '\n' || arr[i] == '\r') ;) {
        arr[i] = 0; 
        i--;
    }
}

/* SHA256 хешування */
void sha256_hash(const char *string, char outbuffer[PSSWD_LEN]) {
  unsigned char hash[SHA256_DIGEST_LENGTH];
  SHA256_CTX sha256;
  SHA256_Init(&sha256);
  SHA256_Update(&sha256, string, strlen(string));
  SHA256_Final(hash, &sha256);

  for (int i = 0; i < SHA256_DIGEST_LENGTH; i++)
    sprintf(outbuffer + (i * 2), "%02x", hash[i]);

  outbuffer[64] = 0;
}

/* Перезаписати stdout для промпта */
void str_overwrite_stdout() {
    printf("\r%s", "> ");
    fflush(stdout);
}

const char *print_commands() {
    return
      "Команди:\n"
      "  /help               - список команд\n"
      "  /users              - показати онлайн користувачів\n"
      "  /search <текст>     - пошук користувачів\n"
      "  /msg <user> <текст> - приватне повідомлення\n"
      "  /history            - історія повідомлень\n"
      "  /quit               - вийти з чату\n\n";
}

