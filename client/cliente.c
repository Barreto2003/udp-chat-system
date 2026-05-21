#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <arpa/inet.h>
#include <pthread.h>
#include <termios.h>
#include <stdbool.h>
#include <math.h>
#include <sys/select.h>
#include <sys/types.h>
#include <sys/socket.h>

#define PORT 12345
#define MAX_BUF_SIZE 1024

#define REGISTER_MESSAGE_ID 0
#define LOGIN_MESSAGE_ID 1
#define NORMAL_MESSAGE_ID 2
#define SHUTTING_CLIENT 3
#define PEOPLE_ACTIVE 4
#define CREATE_GROUP 5
#define GROUP_MESSAGE 6
#define REMOVER_MEMBRO 7
#define REMOVER_GRUPO 8
#define GRUPOS_CLIENTE 9
#define SEND_FILE 10
#define COMPARAR_RECEIVE 11
#define COMPARAR_SENT 12

char bufferReceive[300];
char bufferSent[300];
int indiceSent = 0, indiceReceive = 0;

int sockfd;
struct sockaddr_in server_addr;
bool menuDeOpcoes = false;
int tipoMensagem = 2;

#define MAX 80
#define PORTTCP 8080
#define SA struct sockaddr

void disable_buffering()
{
    struct termios new_attr;
    tcgetattr(STDIN_FILENO, &new_attr);
    new_attr.c_lflag &= ~(ICANON | ECHO);
    tcsetattr(STDIN_FILENO, TCSANOW, &new_attr);
}

void enable_buffering()
{
    struct termios new_attr;
    tcgetattr(STDIN_FILENO, &new_attr);
    new_attr.c_lflag |= (ICANON | ECHO);
    tcsetattr(STDIN_FILENO, TCSANOW, &new_attr);
}

char *create_register_message(const char *username, const char *password, size_t *buffer_len)
{
    size_t user_len = strlen(username);
    size_t pass_len = strlen(password);

    *buffer_len = 3 + user_len + pass_len;

    char *buffer = malloc(*buffer_len);

    *buffer = (char)REGISTER_MESSAGE_ID;
    *(buffer + 1) = (char)user_len;
    *(buffer + 2) = (char)pass_len;
    memcpy(buffer + 3, username, user_len);
    memcpy(buffer + 3 + user_len, password, pass_len);

    return buffer;
}

char *create_login_message(const char *username, const char *password, size_t *buffer_len)
{

    size_t user_len = strlen(username);
    size_t pass_len = strlen(password);

    *buffer_len = 3 + user_len + pass_len;

    char *buffer = malloc(*buffer_len);

    *buffer = (char)LOGIN_MESSAGE_ID;
    *(buffer + 1) = (char)user_len;
    *(buffer + 2) = (char)pass_len;
    memcpy(buffer + 3, username, user_len);
    memcpy(buffer + 3 + user_len, password, pass_len);

    return buffer;
}

char *create_normal_message(const char *message, size_t *buffer_len)
{
    size_t message_len = strlen(message);
    *buffer_len = message_len + 2;
    char *buffer = malloc(*buffer_len + 1);
    *buffer = (char)NORMAL_MESSAGE_ID;
    *(buffer + 1) = (char)message_len;
    memcpy((buffer + 2), message, message_len);
    buffer[*buffer_len] = '\0';
    return buffer;
}

char *shutting_client(const char *message, size_t *buffer_len)
{
    size_t message_len = strlen(message);
    *buffer_len = message_len + 1;
    char *buffer = malloc(*buffer_len);
    *buffer = (char)SHUTTING_CLIENT;
    memcpy(buffer + 1, message, message_len);

    return buffer;
}

char *people_active(const char *message, size_t *buffer_len)
{
    size_t message_len = strlen(message);
    *buffer_len = message_len + 1;
    char *buffer = malloc(*buffer_len);
    *buffer = (char)PEOPLE_ACTIVE;
    memcpy(buffer + 1, message, message_len);

    return buffer;
}

char *create_group_message(const char *message, size_t *buffer_len, const int numOfMembers, const char *nomeDoGrupo)
{

    char *numOfBytesPerPerson = malloc(numOfMembers * sizeof(char));

    size_t messagemLen = strlen(message);
    size_t nomeDoGrupoLen = strlen(nomeDoGrupo);
    int tamanho = 0;
    int j = 0;

    for (size_t i = 0; i < messagemLen; i++)
    {
        if (*(message + i) == ' ' || *(message + i) == '\0')
        {
            *(numOfBytesPerPerson + j) = (char)tamanho;
            j++;
            tamanho = 0;
        }
        else
        {
            tamanho++;
        }
    }

    *buffer_len = messagemLen + nomeDoGrupoLen + numOfMembers + 3;
    char *buffer = malloc(*buffer_len);

    *buffer = (char)CREATE_GROUP;
    *(buffer + 1) = (char)nomeDoGrupoLen;
    *(buffer + 2) = (char)numOfMembers;

    memcpy(buffer + 3, nomeDoGrupo, nomeDoGrupoLen);

    for (int i = 0; i < numOfMembers; i++)
    {
        *(buffer + 3 + i + nomeDoGrupoLen) = *(numOfBytesPerPerson + i);
    }

    memcpy(buffer + 3 + numOfMembers + nomeDoGrupoLen, message, messagemLen);

    free(numOfBytesPerPerson);

    return buffer;
}

char *group_message(size_t *buffer_len, char *nomeGrupo, char *mensagem)
{
    size_t tamanhoDoGrupo = strlen(nomeGrupo);
    size_t tamanhoDaMensagem = strlen(mensagem);
    *buffer_len = tamanhoDaMensagem + tamanhoDoGrupo + 3;
    char *message = malloc(*buffer_len);
    *(message) = (char)GROUP_MESSAGE;
    *(message + 1) = (char)tamanhoDoGrupo;
    *(message + 2) = (char)tamanhoDaMensagem;
    memcpy(message + 3, nomeGrupo, tamanhoDoGrupo);
    memcpy(message + 3 + tamanhoDoGrupo, mensagem, tamanhoDaMensagem);
    return message;
}

void *receive_message(void *arg)
{
    char buffer[MAX_BUF_SIZE];

    while (1)
    {
        socklen_t len = sizeof(server_addr);
        int n = recvfrom(sockfd, (char *)buffer, MAX_BUF_SIZE, 0,
                         (struct sockaddr *)&server_addr, &len);
        if (n < 0)
        {
            perror("Erro ao receber mensagem");
            continue;
        }
        buffer[n] = '\0';
        printf("%s", buffer);
        fflush(stdout);
        buffer[0] = '\0';
    }
    return NULL;
}

char *create_elim_client(const char *nomeDoCliente, const char *nomeDoGrupo, size_t *buffer_len)
{

    size_t nomeDoClienteLen = strlen(nomeDoCliente);
    size_t nomeDoGrupoLen = strlen(nomeDoGrupo);

    *buffer_len = nomeDoClienteLen + nomeDoGrupoLen + 3;
    char *message = malloc(*buffer_len);

    *(message) = (char)REMOVER_MEMBRO;
    *(message + 1) = (char)nomeDoClienteLen;
    *(message + 2) = (char)nomeDoGrupoLen;
    memcpy(message + 3, nomeDoCliente, nomeDoClienteLen);
    memcpy(message + 3 + nomeDoClienteLen, nomeDoGrupo, nomeDoGrupoLen);

    return message;
}

char *elim_group(const char *nomeDoGrupo, size_t *buffer_len)
{
    size_t nomeDoGrupoLen = strlen(nomeDoGrupo);

    *buffer_len = nomeDoGrupoLen + 2;

    char *message = malloc(*buffer_len);
    *(message) = (char)REMOVER_GRUPO;
    *(message + 1) = (char)nomeDoGrupoLen;

    memcpy(message + 2, nomeDoGrupo, nomeDoGrupoLen);

    return message;
}

char *verGruposAtivos(size_t *buffer_len)
{
    *buffer_len = 1;
    char *message = malloc(*buffer_len);
    *(message) = (char)GRUPOS_CLIENTE;
    return message;
}

char *send_File(size_t *buffer_len, const char *fileName)
{
    size_t nomeLength = strlen(fileName);
    *buffer_len = nomeLength + 2;
    char *message = malloc(*buffer_len);
    *(message) = (char)SEND_FILE;

    *(message + 1) = (char)nomeLength;

    memcpy(message + 2, fileName, nomeLength);

    return message;
}

void tcp_File()
{
    int sockfd;
    char buffer[MAX_BUF_SIZE];
    struct sockaddr_in servaddr;

    // Criar socket
    sockfd = socket(AF_INET, SOCK_STREAM, 0);
    if (sockfd == -1)
    {
        perror("Erro ao criar socket");
        exit(1);
    }

    bzero(&servaddr, sizeof(servaddr));
    servaddr.sin_family = AF_INET;
    servaddr.sin_addr.s_addr = inet_addr("127.0.0.1");
    servaddr.sin_port = htons(PORTTCP);

    if (connect(sockfd, (struct sockaddr *)&servaddr, sizeof(servaddr)) != 0)
    {
        perror("Erro ao conectar");
        close(sockfd);
        exit(1);
    }

    printf("Conectado ao servidor TCP.\n");

    if (send(sockfd, "sim", strlen("sim"), 0) < 0)
    {
        perror("Erro ao enviar 'sim'");
        close(sockfd);
        return;
    }

    FILE *ficheiro = NULL;

    ssize_t bytes_recebidos = recv(sockfd, buffer, MAX_BUF_SIZE, 0);

    if (bytes_recebidos > 0 && buffer[0] == 2)
    {
        int tamanhoDoNome = buffer[1];
        char *nome = malloc(tamanhoDoNome + 1);
        memcpy(nome, buffer + 2, tamanhoDoNome);
        nome[tamanhoDoNome] = '\0';

        ficheiro = fopen(nome, "wb");
        if (!ficheiro)
        {
            perror("Erro ao abrir ficheiro");
            free(nome);
            close(sockfd);
            return;
        }

        int dadosInicio = 2 + tamanhoDoNome;
        int tamanhoDados = bytes_recebidos - dadosInicio;
        if (tamanhoDados > 0)
        {
            fwrite(buffer + dadosInicio, 1, tamanhoDados, ficheiro);
        }

        free(nome);
    }

    while ((bytes_recebidos = recv(sockfd, buffer, MAX_BUF_SIZE, 0)) > 0)
    {
        fwrite(buffer, 1, bytes_recebidos, ficheiro);
    }
    fclose(ficheiro);
    close(sockfd);
}

void *tcp_SendFile()
{
    int sock;
    struct sockaddr_in servidor;
    char buffer[MAX_BUF_SIZE];
    FILE *ficheiro = NULL;

    printf("Diga o nome do ficheiro\n");
    enable_buffering();

    char *fileName = malloc(30);

    scanf("%s", fileName);

    sock = socket(AF_INET, SOCK_STREAM, 0);
    if (sock < 0)
    {
        perror("Erro ao criar socket");
        return NULL;
    }

    memset(&servidor, 0, sizeof(servidor));
    servidor.sin_family = AF_INET;
    servidor.sin_port = htons(PORTTCP);
    servidor.sin_addr.s_addr = inet_addr("127.0.0.1");

    if (connect(sock, (struct sockaddr *)&servidor, sizeof(servidor)) < 0)
    {
        perror("Erro ao conectar");
        close(sock);
        return NULL;
    }

    ficheiro = fopen(fileName, "rb");
    if (!ficheiro)
    {
        perror("Erro ao abrir arquivo");
        close(sock);
        return NULL;
    }

    char *mensagem = malloc(strlen(fileName) + 3);
    *(mensagem) = (char)53;
    *(mensagem + 1) = strlen(fileName);
    memcpy(mensagem + 2, fileName, strlen(fileName));
    *(mensagem + 2 + strlen(fileName)) = '\0';
    send(sock, mensagem, strlen(fileName) + 2, 0);
    buffer[0] = '\0';

    size_t bytes;
    while ((bytes = fread(buffer, 1, MAX_BUF_SIZE, ficheiro)) > 0)
    {
        if (send(sock, buffer, bytes, 0) < 0)
        {
            perror("Erro ao enviar dados");
            break;
        }
    }

    printf("Ficheiro enviado.\n");

    fclose(ficheiro);
    shutdown(sock, SHUT_WR);
    close(sock);
    disable_buffering();

    return NULL;
}
unsigned char *compararReceive(size_t *message_len)
{

    *message_len = indiceReceive + 3;
    unsigned char *message = malloc(*message_len);
    if (!message)
        return NULL;
    *(message) = (unsigned char)COMPARAR_RECEIVE;
    *(message + 1) = (unsigned char)(indiceReceive + 1);
    memcpy(message + 2, bufferReceive, indiceReceive + 1);
    return message;
}

unsigned char *compararSent(size_t *message_len)
{
    *message_len = indiceSent + 3;
    unsigned char *message = malloc(*message_len);
    if (!message)
        return NULL;

    message[0] = (unsigned char)COMPARAR_SENT;
    message[1] = (unsigned char)(indiceSent + 1);
    memcpy(message + 2, bufferSent, indiceSent + 1);
    return message;
}

int main()
{
    int sockfd2, connfd;
    sockfd2 = socket(AF_INET, SOCK_STREAM, 0);

    char buffer[MAX_BUF_SIZE];
    memset(bufferReceive, 0, 300);
    memset(bufferSent, 0, 300);
    fd_set readfds;
    if ((sockfd = socket(AF_INET, SOCK_DGRAM, 0)) < 0)
    {
        perror("Erro ao criar o socket");
        exit(EXIT_FAILURE);
    }
    socklen_t len = sizeof(server_addr);
    memset(&server_addr, 0, sizeof(server_addr));

    server_addr.sin_family = AF_INET;
    server_addr.sin_port = htons(PORT);
    server_addr.sin_addr.s_addr = inet_addr("127.0.0.1");

    bool logar = true;
    while (logar)
    {

    loginOutraVez:
        printf("Se quiser efetuar registo envie 1, se quiser fazer o login envie 2\n");
        char input2[100];
        scanf("%s", input2);

        // registo
        if (strcmp(input2, "1") == 0)
        {
            printf("Envie o username que pretende ter e separado por um espaço a palavra pass, por exemplo: joao123 pass321\n");
            char username[50];
            char password[50];
            scanf("%s %s", username, password);
            size_t message_len;
            char *message = create_register_message(username, password, &message_len);
            int n = sendto(sockfd, message, message_len, 0, (struct sockaddr *)&server_addr, len);
        }
        else if (strcmp(input2, "2") == 0)
        {
            printf("Envie o respetivo username que pretende entrar e separado por um espaço a palavra pass, por exemplo: joao123 pass321\n");
            char username[50];
            char password[50];
            scanf("%s %s", username, password);
            size_t message_len;
            char *message = create_login_message(username, password, &message_len);
            int n = sendto(sockfd, message, message_len, 0, (struct sockaddr *)&server_addr, len);
        }
        else
        {
            goto loginOutraVez;
        }
        int n = recvfrom(sockfd, (char *)buffer, MAX_BUF_SIZE, 0,
                         (struct sockaddr *)&server_addr, &len);

        int respostaServer = buffer[0];
        buffer[0] = '\0';
        for (int i = 0; i < strlen(buffer); i++)
        {
            printf("%d\n", buffer[i]);
        }
        if (respostaServer == 1)
        {
            logar = false;
        }
        else
        {
            logar = true;
            printf("Credenciais erradas\n");
        }
    }
    disable_buffering();
    printf("Prima a tecla ESC para aceder ao menu de opções\n");
    char *nomegrupo;
    while (1)
    {

        FD_ZERO(&readfds);
        FD_SET(STDIN_FILENO, &readfds);
        FD_SET(sockfd, &readfds);

        int maxfd = sockfd > STDIN_FILENO ? sockfd : STDIN_FILENO;

        int activity = select(maxfd + 1, &readfds, NULL, NULL, NULL);

        if (activity < 0)
        {
            perror("select");
            break;
        }

        // se o utilizador escrever mensagem
        if (FD_ISSET(STDIN_FILENO, &readfds))
        {
            socklen_t len = sizeof(server_addr);

            buffer[0] = getchar();
            buffer[1] = '\0';

            if (buffer[0] == 27)
            {
                enable_buffering();

                char resposta[100];

                printf("\nDigite 1 para ver quais outros clientes estão ativos\nDigite 2 para se desconectar\nDigite 3 para voltar normalmente a falar no servidor\nDigite 4 para entrar no menu dos grupos\nDigite 5 para enviar um ficheiro\n");
                scanf("%s", resposta);

                if (strcmp(resposta, "1") == 0)
                {
                    size_t message_len;
                    char *messageToSend = people_active(buffer, &message_len);
                    sendto(sockfd, messageToSend, message_len, 0, (struct sockaddr *)&server_addr, len);
                    free(messageToSend);
                    buffer[0] = getchar();
                    buffer[1] = '\0';
                }
                else if (strcmp(resposta, "2") == 0)
                {
                    size_t message_len;
                    char *message = shutting_client(buffer, &message_len);

                    sendto(sockfd, message, message_len, 0, (struct sockaddr *)&server_addr, len);
                    free(message);
                    printf("Encerrando cliente...\n");
                    exit(1);
                }
                else if (strcmp(resposta, "3") == 0)
                {
                    menuDeOpcoes = false;
                    tipoMensagem = 2;
                    buffer[0] = getchar();
                    buffer[1] = '\0';
                }
                else if (strcmp(resposta, "4") == 0)
                {

                    printf("Digite 1 para criar um grupo\nDigite 2 para enviar mensagem para um grupo\nDigite 3 para remover um elemento de um grupo\nDigite 4 para eliminar um grupo\nDigite 5 para ver os grupos a que pertence\n");
                    scanf("%s", resposta);
                    if (strcmp(resposta, "1") == 0)
                    {
                    grupo:
                        enable_buffering();

                        char *nomeDoGrupo = malloc(30);
                        int numOfMembers;
                        printf("Diga o numero de membros\n");
                        scanf("%d", &numOfMembers);
                        printf("Diga como quer que se chame o grupo\n");
                        scanf("%s", nomeDoGrupo);

                        char *message = malloc(15 * numOfMembers + numOfMembers + strlen(nomeDoGrupo) + 3);
                        memset(message, 0, 15 * numOfMembers + numOfMembers + strlen(nomeDoGrupo) + 3);
                        char *temp = malloc(15);

                        for (int i = 0; i < numOfMembers; i++)
                        {

                            printf("Diga o nome do %dº user\n", i + 1);
                            scanf("%s", temp);

                            strcat(message, temp);
                            strcat(message, " ");
                        }

                        size_t messageLen;

                        char *messagemTemporaria = create_group_message(message, &messageLen, numOfMembers, nomeDoGrupo);

                        sendto(sockfd, messagemTemporaria, messageLen, 0, (struct sockaddr *)&server_addr, len);
                        socklen_t len = sizeof(server_addr);

                        memset(buffer, 0, MAX_BUF_SIZE);
                        free(temp);
                        free(messagemTemporaria);
                        free(message);
                        free(nomeDoGrupo);
                    }
                    else if (strcmp(resposta, "2") == 0)
                    {
                        menuDeOpcoes = false;
                        nomegrupo = malloc(30);
                        printf("Indique o nome do grupo em que gostaria de enviar mensagem: \n");
                        scanf("%s", nomegrupo);
                        tipoMensagem = 6;
                        buffer[0] = getchar();
                        buffer[1] = '\0';
                    }
                    else if (strcmp(resposta, "3") == 0)
                    {
                        menuDeOpcoes = false;
                        char *grupo = malloc(30);
                        printf("Indique o nome do grupo do qual pretende eliminar um mebro\n");
                        scanf("%s", grupo);
                        char *membro = malloc(30);
                        printf("Indique o membro que pretende remover: \n");
                        scanf("%s", membro);
                        size_t messageLen;
                        char *message = create_elim_client(membro, grupo, &messageLen);

                        sendto(sockfd, message, messageLen, 0, (struct sockaddr *)&server_addr, len);
                        buffer[0] = getchar();
                        buffer[1] = '\0';
                    }
                    else if (strcmp(resposta, "4") == 0)
                    {

                        menuDeOpcoes = false;
                        char *nomeDoGrupo = malloc(30);
                        printf("Indique o nome do grupo que pretende eliminar\n");
                        scanf("%s", nomeDoGrupo);

                        size_t buffer_Len;

                        char *message = elim_group(nomeDoGrupo, &buffer_Len);

                        sendto(sockfd, message, buffer_Len, 0, (struct sockaddr *)&server_addr, len);
                        buffer[0] = getchar();
                        buffer[1] = '\0';
                    }
                    else if (strcmp(resposta, "5") == 0)
                    {
                        menuDeOpcoes = false;
                        size_t buffer_Len;
                        char *message = verGruposAtivos(&buffer_Len);

                        sendto(sockfd, message, buffer_Len, 0, (struct sockaddr *)&server_addr, len);
                        buffer[0] = getchar();
                        buffer[1] = '\0';
                    }
                }
                else if (strcmp(resposta, "5") == 0)
                {
                    menuDeOpcoes = false;

                    char indice = SEND_FILE;

                    sendto(sockfd, &indice, 1, 0, (struct sockaddr *)&server_addr, len);
                }

                disable_buffering();
            }

            size_t message_len;

            if (tipoMensagem == 2)
            {
                char *messageToSend = create_normal_message(buffer, &message_len);
                strcat(bufferSent, messageToSend);
                indiceSent += message_len;
                sendto(sockfd, messageToSend, message_len, 0, (struct sockaddr *)&server_addr, len);
            }
            else if (tipoMensagem == 6)
            {
                char *messagem = group_message(&message_len, nomegrupo, buffer);
                strcat(bufferSent, messagem);
                indiceSent += message_len;
                sendto(sockfd, messagem, message_len, 0, (struct sockaddr *)&server_addr, len);
            }
        }

        // Se chegou uma mensagem do servidor
        if (FD_ISSET(sockfd, &readfds))
        {
            socklen_t len = sizeof(server_addr);
            int n = recvfrom(sockfd, (char *)buffer, MAX_BUF_SIZE, 0,
                             (struct sockaddr *)&server_addr, &len);

            if (n < 0)
            {
                perror("Erro ao receber mensagem");
                continue;
            }

            if (*(buffer) == 77)
            {
                int tamanhoDoAviso = *(buffer + 1);
                char *aviso = malloc(tamanhoDoAviso);
                memcpy(aviso, buffer + 2, tamanhoDoAviso);
                printf("\n%s\n", aviso);
                memset(buffer, 0, sizeof(buffer));
                continue;
            }
            buffer[n] = '\0';

            strncat(bufferReceive, buffer, n);

            indiceReceive += n;

            if (n < 0)
            {
                perror("Erro ao receber mensagem");
                continue;
            }
            buffer[n] = '\0';
            if (strcmp(buffer, "Algum utilizador digitado nao se encontra na lista de utilizadores registados") == 0 || strcmp(buffer, "Já existe um grupo com esse nome, troque") == 0)
            {
                printf("%s\n", buffer);
                goto grupo;
            }
            if (strcmp(buffer, "Grupo criado com sucesso") == 0)
            {
                menuDeOpcoes = false;
            }
            if (strcmp(buffer, "Não pertence a este grupo, irá voltar a enviar mensagens para o chat geral") == 0 || strcmp(buffer, "Este grupo não existe") == 0)
            {
                menuDeOpcoes = false;
                tipoMensagem = 2;
                printf("\n");
            }
            if (strcmp(buffer, "Saiam daqui ursos") == 0)
            {
                tipoMensagem = 2;
            }
            if (strcmp(buffer, "Um cliente esta a enviar um ficheiro.") == 0)
            {

                printf("\nPrentende transferir o ficheiro?\nEm caso afirmativo digite 1 e em caso negativo prima 0\n");

                enable_buffering();
                char *answer = malloc(10);
                scanf("%s", answer);
                if (strcmp(answer, "1") == 0)
                {
                    tcp_File();
                    sendto(sockfd, "Recebi", strlen("Recebi"), 0, (struct sockaddr *)&server_addr, len);
                    printf("Download completed. Press Enter");
                }
                free(answer);
                buffer[0] = '\0';
                disable_buffering();
            }
            if (strcmp(buffer, "Indique o nome do ficheiro que quer enviar:") == 0)
            {
                tcp_SendFile();
                buffer[0] = '\0';
            }

            printf("%s", buffer);
            fflush(stdout);
            buffer[0] = '\0';
        }
        if (indiceReceive >= 150)
        {
            size_t messageLen;
            unsigned char *message = compararReceive(&messageLen);
            sendto(sockfd, message, messageLen, 0, (struct sockaddr *)&server_addr, len);
            memset(bufferReceive, 0, 300);
            free(message);
            bufferReceive[0] = '\0';
            indiceReceive = 0;
        }
        if (indiceSent >= 150)
        {
            size_t messageLen;
            unsigned char *message = compararSent(&messageLen);
            sendto(sockfd, message, messageLen, 0, (struct sockaddr *)&server_addr, len);
            memset(bufferSent, 0, 300);
            free(message);
            bufferSent[0] = '\0';
            indiceSent = 0;
        }
    }

    enable_buffering();
    close(sockfd);
    return 0;
}