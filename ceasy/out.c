#include <stdio.h>
#include <stdbool.h>
#include <stdlib.h>
#include <time.h>
#include <windows.h>
#include <string.h>
#include <conio.h>

char* _app_title = "Application";


char input1[256] = "";
int main() {
srand(time(NULL));
printf("est ce que tu aimes la BR ?\n");
ShowWindow(GetConsoleWindow(), SW_SHOW);
printf("repond pa oui ou non : ");
scanf("%s", input1);
if (strcmp(input1, "oui") == 0) {
printf("moi aussi stv on se capte\n");
}
else {
printf("tu connais pas se qui est bon....\n");
}
}
