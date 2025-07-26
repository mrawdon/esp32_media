#include "csv.h"


static const char *TAG = "CSV";


size_t readField(FILE* file, char* str, size_t size, char* delim) {
  ESP_LOGI(TAG, "read size %d",size);
  int ch;
  size_t n = 0;
  while ((n + 1) < size) {
    ESP_LOGI(TAG, "calling fgetc");
    ch = fgetc(file);
    if(ch == EOF){
      ESP_LOGI(TAG, "Got eof");
      return EOF;
    }
    ESP_LOGI(TAG, "read ch %s",ch);
    // Delete CR.
    if (ch == '\r') {
      continue;
    }
    str[n++] = ch;
    if (strchr(delim, ch)) {
        break;
    }
  }
  str[n] = '\0';
  return n;
}





