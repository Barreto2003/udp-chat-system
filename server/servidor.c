#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <arpa/inet.h>
#include <stdbool.h>
#include <math.h>
#include <pthread.h>
#include <sys/select.h>
#include <sys/types.h>
#include <sys/socket.h>
#include <time.h>
#include <asm-generic/socket.h>

#define PORT 12345
#define MAX_BUF_SIZE 1024

#define MAX 80
#define PORTTCP 8080
#define SA struct sockaddr

int numeroFicheiro = 0;

int idGeral = 0;
int idGrupos = 0;
bool ficheiroRecebido = false;
typedef struct
{
    struct sockaddr_in address;
    int active;
    int id;
    char message[MAX_BUF_SIZE];
    int ultimo_escritor;
    char *palavraPasse;
    char *name;
    int falarNoGrupo;
    int grupoAtual;
    char bufferReceive[300];
    char bufferSent[300];
    int indiceSent;
    int indiceReceive;

} Client;

typedef struct
{
    int numDeClientes;
    char *nomeDoGrupo;
    int id;
    int liderDoGrupo;
    Client **membrosDoGrupo;

} Grupo;

typedef struct
{
    int client_socket;
    char *fileName;
    char *serverfile;
} ThreadArgs;

Grupo grupos[50];
Client clientes[100];
Client ficheirosASerEnviados[20][15];

int encontrarCliente(Client clientes[], char *user)
{
    int result = 0;
    for (int i = 0; i < idGeral; i++)
    {
        if (strcmp(clientes[i].name, user) == 0)
        {
            result = 1;
            break;
        }
    }
    return result;
}

int getClientByAddress(struct sockaddr_in address)
{

    for (int i = 0; i < idGeral; i++)
    {
        if (clientes[i].address.sin_addr.s_addr == address.sin_addr.s_addr && clientes[i].address.sin_family == address.sin_family && clientes[i].address.sin_port == address.sin_port)
        {
            return i;
        }
    }
}

int devolverIdCliente(Client clientes[], char *user)
{
    int j = -1;
    for (int i = 0; i < idGeral; i++)
    {
        if (strcmp(clientes[i].name, user) == 0)
        {
            j = i;
            break;
        }
    }
    return j;
}

Client *devolverClient(Client clientes[], char *user)
{
    for (int i = 0; i < idGeral; i++)
    {
        if (strcmp(clientes[i].name, user) == 0)
        {
            return &clientes[i];
        }
    }
}

void *sendMessageToEveryone(char *message, size_t messageLen, int sockfd, struct sockaddr_in address, socklen_t client_addr_len)
{

    int senderId = getClientByAddress(address);
    char *nomeDoEmissor = clientes[senderId].name;
    size_t nomeLen = strlen(nomeDoEmissor);
    const char *separador = ": ";
    size_t sepLen = strlen(separador);
    const char *newline = "\n";
    size_t newlineLen = strlen(newline);
    char mensagem[MAX_BUF_SIZE];
    size_t fullLen = 0;

    for (int i = 0; i < idGeral; i++)
    {
        if (clientes[i].active == 1)
        {
            if (clientes[i].ultimo_escritor != senderId)
            {
                fullLen = newlineLen + nomeLen + sepLen + messageLen;

                memcpy(mensagem, newline, newlineLen);
                memcpy(mensagem + newlineLen, nomeDoEmissor, nomeLen);
                memcpy(mensagem + newlineLen + nomeLen, separador, sepLen);
                memcpy(mensagem + newlineLen + nomeLen + sepLen, message, messageLen);
                mensagem[fullLen] = '\0';
                clientes[i].ultimo_escritor = senderId;
            }
            else
            {
                fullLen = messageLen;
                memcpy(mensagem, message, messageLen);
                mensagem[fullLen] = '\0';
            }
            strcat(clientes[i].bufferSent, mensagem);
            *(clientes[i].bufferSent + strlen(clientes[i].bufferSent)) = '\0';
            clientes[i].indiceSent += fullLen;
            sendto(sockfd, mensagem, fullLen, 0, (struct sockaddr *)&clientes[i].address, client_addr_len);
        }
    }
    printf("%s: %s\n", clientes[senderId].name, mensagem);
}

void *sendMessageToEveryoneLessMe(char *message, size_t messageLen, int sockfd, struct sockaddr_in address, socklen_t client_addr_len)
{

    int senderId = getClientByAddress(address);
    char *nomeDoEmissor = clientes[senderId].name;
    size_t nomeLen = strlen(nomeDoEmissor);
    const char *separador = ": ";
    size_t sepLen = strlen(separador);
    const char *newline = "\n";
    size_t newlineLen = strlen(newline);
    char mensagem[MAX_BUF_SIZE];
    size_t fullLen = 0;

    for (int i = 0; i < idGeral; i++)
    {
        if (clientes[i].active == 1 && clientes[i].id != senderId)
        {

            fullLen = messageLen;
            memcpy(mensagem, message, messageLen);
            mensagem[fullLen] = '\0';

            strcat(clientes[i].bufferSent, mensagem);
            *(clientes[i].bufferSent + strlen(clientes[i].bufferSent)) = '\0';
            clientes[i].indiceSent += fullLen;
            sendto(sockfd, mensagem, fullLen, 0, (struct sockaddr *)&clientes[i].address, client_addr_len);
        }
    }
    printf("%s: %s\n", clientes[senderId].name, mensagem);
}

int encontrar_Id_group(char *nomeGrupo)
{
    for (int i = 0; i < idGrupos; i++)
    {
        if (strcmp(grupos[i].nomeDoGrupo, nomeGrupo) == 0)
        {
            return grupos[i].id;
        }
    }
    return -1;
}

// metodo para falar no grupo x:
void *sendMessageToGroup(char *message, size_t messageLen, int sockfd, struct sockaddr_in address, socklen_t client_addr_len, char *nomeGrupo)
{
    size_t nomeGrupoLen = strlen(nomeGrupo);
    size_t nomeGrupofinalLen = nomeGrupoLen + 2;
    char *nomeGrupoFinal = malloc(nomeGrupofinalLen);
    *nomeGrupoFinal = '[';
    memcpy(nomeGrupoFinal + 1, nomeGrupo, nomeGrupoLen);
    *(nomeGrupoFinal + nomeGrupofinalLen - 1) = ']';
    *(nomeGrupoFinal + nomeGrupofinalLen) = '\0';

    int idGrupo = encontrar_Id_group(nomeGrupo);
    int senderId = getClientByAddress(address);
    char *nomeDoEmissor = clientes[senderId].name;
    size_t nomeLen = strlen(nomeDoEmissor);
    const char *separador = ": ";
    size_t sepLen = strlen(separador);
    const char *newline = "\n";
    size_t newlineLen = strlen(newline);
    char mensagem[MAX_BUF_SIZE];
    size_t fullLen = 0;

    Grupo atual = grupos[idGrupo];
    Client **grupoM = atual.membrosDoGrupo;

    for (int i = 0; i < atual.numDeClientes; i++)
    {
        if (grupoM[i]->active == 1)
        {
            if (grupoM[i]->ultimo_escritor != senderId)
            {
                fullLen = newlineLen + nomeLen + sepLen + messageLen + nomeGrupofinalLen;

                memcpy(mensagem, newline, newlineLen);
                memcpy(mensagem + newlineLen, nomeGrupoFinal, nomeGrupofinalLen);
                memcpy(mensagem + nomeGrupofinalLen + newlineLen, nomeDoEmissor, nomeLen);
                memcpy(mensagem + newlineLen + nomeGrupofinalLen + nomeLen, separador, sepLen);
                memcpy(mensagem + newlineLen + nomeLen + sepLen + nomeGrupofinalLen, message, messageLen);
                mensagem[fullLen] = '\0';
                grupoM[i]->ultimo_escritor = senderId;
            }
            else
            {
                fullLen = messageLen;
                memcpy(mensagem, message, messageLen);
                mensagem[fullLen] = '\0';
            }
            strcat(clientes[i].bufferSent, mensagem);
            *(clientes[i].bufferSent + strlen(clientes[i].bufferSent)) = '\0';
            clientes[i].indiceSent += fullLen;
            sendto(sockfd, mensagem, fullLen, 0, (struct sockaddr *)&grupoM[i]->address, client_addr_len);
        }
    }
    printf("%s: %s\n", nomeDoEmissor, mensagem);
}

void *sendMessageToGroupLessMe(char *message, size_t messageLen, int sockfd, struct sockaddr_in address, socklen_t client_addr_len, char *nomeGrupo)
{
    size_t nomeGrupoLen = strlen(nomeGrupo);
    size_t nomeGrupofinalLen = nomeGrupoLen + 2;
    char *nomeGrupoFinal = malloc(nomeGrupofinalLen);
    *nomeGrupoFinal = '[';
    memcpy(nomeGrupoFinal + 1, nomeGrupo, nomeGrupoLen);
    *(nomeGrupoFinal + nomeGrupofinalLen - 1) = ']';
    *(nomeGrupoFinal + nomeGrupofinalLen) = '\0';

    int idGrupo = encontrar_Id_group(nomeGrupo);
    int senderId = getClientByAddress(address);
    char *nomeDoEmissor = clientes[senderId].name;
    size_t nomeLen = strlen(nomeDoEmissor);
    const char *separador = ": ";
    size_t sepLen = strlen(separador);
    const char *newline = "\n";
    size_t newlineLen = strlen(newline);
    char mensagem[MAX_BUF_SIZE];
    size_t fullLen = 0;

    Grupo atual = grupos[idGrupo];
    Client **grupoM = atual.membrosDoGrupo;

    for (int i = 0; i < atual.numDeClientes; i++)
    {
        if (grupoM[i]->active == 1 && grupoM[i]->id != senderId)
        {
            if (grupoM[i]->ultimo_escritor != senderId)
            {
                fullLen = newlineLen + nomeLen + sepLen + messageLen + nomeGrupofinalLen;

                memcpy(mensagem, newline, newlineLen);
                memcpy(mensagem + newlineLen, nomeGrupoFinal, nomeGrupofinalLen);
                memcpy(mensagem + nomeGrupofinalLen + newlineLen, nomeDoEmissor, nomeLen);
                memcpy(mensagem + newlineLen + nomeGrupofinalLen + nomeLen, separador, sepLen);
                memcpy(mensagem + newlineLen + nomeLen + sepLen + nomeGrupofinalLen, message, messageLen);
                mensagem[fullLen] = '\0';
                grupoM[i]->ultimo_escritor = senderId;
            }
            else
            {
                fullLen = messageLen;
                memcpy(mensagem, message, messageLen);
                mensagem[fullLen] = '\0';
            }

            strcat(clientes[i].bufferSent, mensagem);
            *(clientes[i].bufferSent + strlen(clientes[i].bufferSent)) = '\0';
            clientes[i].indiceSent += fullLen;
            sendto(sockfd, mensagem, fullLen, 0, (struct sockaddr *)&grupoM[i]->address, client_addr_len);
        }
    }
    printf("%s: %s\n", nomeDoEmissor, mensagem);
}

void showNames()
{
    for (int i = 0; i < idGeral; i++)
    {
        printf("%s\n", clientes[i].name);
    }
}

char *showActiveClients()
{
    char *peopleActive = malloc(1000);
    if (!peopleActive)
        return NULL;
    peopleActive[0] = '\0';

    for (int i = 0; i < idGeral; i++)
    {
        if (clientes[i].active == 1)
        {
            strcat(peopleActive, " ");
            strcat(peopleActive, clientes[i].name);
        }
    }

    return peopleActive;
}

void carregarGrupo()
{

    FILE *ficheiro;

    ficheiro = fopen("Grupos.txt", "r");

    char *nomeDoGrupo = malloc(15);
    char *temp = malloc(15);

    char *nomeDoLider = malloc(15);
    int numeroDeMembros;

    while (fscanf(ficheiro, "%99s", nomeDoGrupo) == 1)
    {

        fscanf(ficheiro, "%d", &numeroDeMembros);
        char grupo[numeroDeMembros][15];

        int i = 0;
        while (fscanf(ficheiro, "%99s", temp) == 1)
        {
            if (i == 0)
            {
                strcpy(nomeDoLider, temp);
            }

            if (strcmp(temp, ".") == 0)
                break;
            ;

            strcpy(grupo[i], temp);
            i++;
        }

        Grupo grupoTemp;
        grupoTemp.id = idGrupos;
        grupoTemp.numDeClientes = numeroDeMembros;
        grupoTemp.liderDoGrupo = devolverIdCliente(clientes, nomeDoLider);
        grupoTemp.membrosDoGrupo = malloc(numeroDeMembros * sizeof(Client *));
        int sizeNomeGrupo = strlen(nomeDoGrupo);
        grupoTemp.nomeDoGrupo = malloc(sizeNomeGrupo + 1);

        memcpy(grupoTemp.nomeDoGrupo, nomeDoGrupo, sizeNomeGrupo);

        grupoTemp.nomeDoGrupo[sizeNomeGrupo] = '\0';

        for (int i = 0; i < numeroDeMembros; i++)
        {
            grupoTemp.membrosDoGrupo[i] = devolverClient(clientes, grupo[i]);
        }

        grupos[grupoTemp.id] = grupoTemp;
        idGrupos++;
    }
    fclose(ficheiro);
}

void carregarDadosDoFicheiro()
{

    FILE *clientFile;
    clientFile = fopen("Clientes.txt", "r");

    char *user = malloc(15);
    char *pass = malloc(15);

    while (fscanf(clientFile, "%15s", user) == 1)
    {
        int sizeUser = strlen(user);
        struct sockaddr_in clientaddr;

        fscanf(clientFile, "%15s", pass);
        int sizePass = strlen(pass);

        Client newClient;
        newClient.active = 0;
        newClient.address = clientaddr;
        newClient.id = idGeral;
        newClient.ultimo_escritor = -1;
        newClient.falarNoGrupo = 0;
        newClient.indiceReceive = 0;
        newClient.indiceSent = 1;
        newClient.bufferReceive[0] = '\0';
        newClient.bufferSent[0] = '\0';

        newClient.name = malloc(sizeUser + 1);
        newClient.palavraPasse = malloc(sizePass + 1);
        strncpy(newClient.name, user, sizeUser);
        newClient.name[sizeUser] = '\0';
        strncpy(newClient.palavraPasse, pass, sizePass);
        newClient.palavraPasse[sizePass] = '\0';
        clientes[idGeral] = newClient;
        idGeral++;
    }

    fclose(clientFile);
}

void ficheiroRegisto(char *username, char *password)
{
    FILE *clientFile;
    clientFile = fopen("Clientes.txt", "a");
    fprintf(clientFile, "%s ", username);
    fprintf(clientFile, "%s\n", password);
    fclose(clientFile);
}

int group_contains_client(int idCliente, Grupo grupo)
{

    Client **membros = grupo.membrosDoGrupo;

    for (int i = 0; i < grupo.numDeClientes; i++)
    {
        if (membros[i]->id == idCliente)
        {
            return 1;
        }
    }
    return -1;
}

void removeClient(int sockfd, int idCliente, Grupo grupo)
{

    Client **membros = grupo.membrosDoGrupo;

    Client **listaAtualizada = malloc(grupo.numDeClientes);

    int j = 0;

    for (int i = 0; i < grupo.numDeClientes; i++)
    {

        if (membros[i]->id != idCliente)
        {
            listaAtualizada[j] = membros[i];
            j++;
        }
    }

    char *namegrupo = grupo.nomeDoGrupo;

    char mensagem[256];
    snprintf(mensagem, sizeof(mensagem), "\nFoi removido do grupo %s", namegrupo);

    sendto(sockfd, mensagem, strlen(mensagem) + 1, 0, (struct sockaddr *)&clientes[idCliente].address, sizeof(clientes[idCliente].address));
    grupos[grupo.id].membrosDoGrupo = listaAtualizada;
    grupos[grupo.id].numDeClientes -= 1;
}

void removeGroup(Grupo grupos[], Grupo grupo, int sockfd, struct sockaddr_in clientaddr, socklen_t clientaddr_len, char *nomeGrupo)
{
    int j = 0;
    for (int i = 0; i < idGrupos; i++)
    {

        if (grupos[i].id != grupo.id)
        {
            grupos[j] = grupos[i];
            j++;
        }
    }
    idGrupos = j;
}
void atualizarGrupos()
{
    FILE *ficheiro;
    ficheiro = fopen("Grupos.txt", "w");

    for (int i = 0; i < idGrupos; i++)
    {
        fprintf(ficheiro, "%s\n", grupos[i].nomeDoGrupo);
        fprintf(ficheiro, "%d\n", grupos[i].numDeClientes);
        fprintf(ficheiro, "%s ", clientes[grupos[i].liderDoGrupo].name);

        for (int j = 0; j < grupos[i].numDeClientes; j++)
        {
            Client *temp = grupos[i].membrosDoGrupo[j];

            if (strcmp(temp->name, clientes[grupos[i].liderDoGrupo].name) != 0)
            {
                fprintf(ficheiro, "%s ", temp->name);
            }
        }
        fprintf(ficheiro, "\n.\n");
    }
    fclose(ficheiro);
}

void *handle_client(void *arg)
{
    ThreadArgs *args = (ThreadArgs *)arg;
    int client_socket = args->client_socket;
    const char *fileName = args->fileName;
    const char *serverfile = args->serverfile;
    free(args);

    char buffer[MAX_BUF_SIZE];
    if (access(fileName, F_OK) != 0)
        perror("O ficheiro não existe mesmo");

    FILE *ficheiro = fopen(serverfile, "rb");

    if (!ficheiro)
    {
        perror("Erro ao abrir ficheiro");
        close(client_socket);
        pthread_exit(NULL);
    }
    int nomeLen = strlen(fileName);
    int tamanhoDaMensagem = 2 + nomeLen;
    char *message = malloc(tamanhoDaMensagem);

    message[0] = 2;
    message[1] = nomeLen;
    memcpy(message + 2, fileName, nomeLen);

    send(client_socket, message, tamanhoDaMensagem, 0);
    free(message);

    ssize_t bytes;
    while ((bytes = fread(buffer, 1, MAX_BUF_SIZE, ficheiro)) > 0)
    {
        if (send(client_socket, buffer, bytes, 0) < 0)
        {
            perror("Erro ao enviar ficheiro");
            break;
        }
    }

    fclose(ficheiro);
    close(client_socket);
    pthread_exit(NULL);
}

void *servidorTCP()
{
    int servidor_fd;
    struct sockaddr_in endereco;
    socklen_t addrlen = sizeof(endereco);
    char buffer[MAX_BUF_SIZE];

    servidor_fd = socket(AF_INET, SOCK_STREAM, 0);
    if (servidor_fd < 0)
    {
        perror("Erro ao criar socket");
        exit(EXIT_FAILURE);
    }

    int opt = 1;
    if (setsockopt(servidor_fd, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt)) < 0 ||
        setsockopt(servidor_fd, SOL_SOCKET, SO_REUSEPORT, &opt, sizeof(opt)) < 0)
    {
        perror("Erro no setsockopt");
        close(servidor_fd);
        exit(EXIT_FAILURE);
    }

    memset(&endereco, 0, sizeof(endereco));
    endereco.sin_family = AF_INET;
    endereco.sin_addr.s_addr = INADDR_ANY;
    endereco.sin_port = htons(PORTTCP);

    if (bind(servidor_fd, (struct sockaddr *)&endereco, sizeof(endereco)) < 0)
    {
        perror("Erro no bind");
        close(servidor_fd);
        exit(EXIT_FAILURE);
    }

    if (listen(servidor_fd, 5) < 0)
    {
        perror("Erro no listen");
        close(servidor_fd);
        exit(EXIT_FAILURE);
    }

    printf("Servidor TCP à escuta...\n");

    int client_fd = accept(servidor_fd, (struct sockaddr *)&endereco, &addrlen);
    if (client_fd < 0)
    {
        perror("Erro no accept inicial");
        close(servidor_fd);
        exit(EXIT_FAILURE);
    }

    read(client_fd, buffer, MAX_BUF_SIZE);

    char *nomeDoFicheiro;
    int nomeDoFicheiroLenght;
    if (*(buffer) == 53)
    {
        int sizeNome = *(buffer + 1);
        nomeDoFicheiroLenght = *(buffer + 1);
        nomeDoFicheiro = malloc(nomeDoFicheiroLenght + 1);
        memcpy(nomeDoFicheiro, buffer + 2, nomeDoFicheiroLenght);
        nomeDoFicheiro[nomeDoFicheiroLenght] = '\0';
    }
    char stringTemp[50];
    sprintf(stringTemp, "ficheiroDoSevidor%d", numeroFicheiro);
    numeroFicheiro++;
    FILE *ficheiro = fopen(stringTemp, "wb");
    if (!ficheiro)
    {
        perror("Erro a criar ficheiro");
        close(client_fd);
        close(servidor_fd);
        exit(EXIT_FAILURE);
    }
    ssize_t bytes;
    while ((bytes = read(client_fd, buffer, MAX_BUF_SIZE)) > 0)
    {
        fwrite(buffer, 1, bytes, ficheiro);
    }

    fclose(ficheiro);
    close(client_fd);

    ficheiroRecebido = true;

    time_t inicio = time(NULL);

    while (difftime(time(NULL), inicio) < 10.0)
    {
        fd_set read_fds;
        FD_ZERO(&read_fds);
        FD_SET(servidor_fd, &read_fds);

        struct timeval timeout;
        timeout.tv_sec = 1;
        timeout.tv_usec = 0;

        int ready = select(servidor_fd + 1, &read_fds, NULL, NULL, &timeout);
        if (ready < 0)
        {
            perror("Erro no select");
            break;
        }
        else if (ready == 0)
        {
            continue;
        }

        int *novo_socket = malloc(sizeof(int));
        *novo_socket = accept(servidor_fd, (struct sockaddr *)&endereco, &addrlen);
        if (*novo_socket < 0)
        {
            perror("Erro no accept");
            free(novo_socket);
            continue;
        }

        ThreadArgs *args = malloc(sizeof(ThreadArgs));
        args->client_socket = *novo_socket;
        args->fileName = malloc(nomeDoFicheiroLenght + 1);
        args->serverfile = malloc(strlen(stringTemp) + 1);
        memcpy(args->serverfile, stringTemp, strlen(stringTemp));
        *(args->serverfile + strlen(stringTemp)) = '\0';
        memcpy(args->fileName, nomeDoFicheiro, nomeDoFicheiroLenght);
        *(args->fileName + nomeDoFicheiroLenght) = '\0';

        pthread_t tid;
        pthread_create(&tid, NULL, handle_client, args);
        pthread_detach(tid);
        free(novo_socket);
    }

    printf("Tempo esgotado. Servidor a encerrar.\n");

    free(nomeDoFicheiro);
    close(servidor_fd);
    return NULL;
}

int main()
{

    FILE *grupoficheiro = fopen("Grupos.txt", "a");
    fclose(grupoficheiro);

    FILE *clientFile = fopen("Clientes.txt", "a");
    fclose(clientFile);

    int sockfd;
    char buffer[MAX_BUF_SIZE];
    struct sockaddr_in serveraddr, clientaddr;

    if ((sockfd = socket(AF_INET, SOCK_DGRAM, 0)) < 0)
    {
        perror("socket creation failed");
        exit(EXIT_FAILURE);
    }

    memset(&serveraddr, 0, sizeof(serveraddr));
    memset(&clientaddr, 0, sizeof(clientaddr));

    serveraddr.sin_family = AF_INET;
    serveraddr.sin_addr.s_addr = INADDR_ANY;
    serveraddr.sin_port = htons(PORT);

    if (bind(sockfd, (const struct sockaddr *)&serveraddr, sizeof(serveraddr)) < 0)
    {
        perror("Erro ao associar o socket");
        close(sockfd);
        exit(EXIT_FAILURE);
    }

    socklen_t clientaddr_len = sizeof(clientaddr);

    printf("Servidor esperando por datagramas na porta %d...\n", PORT);

    memset(clientes, 0, sizeof(clientes));

    carregarDadosDoFicheiro();
    carregarGrupo();

    while (1)
    {
        memset(buffer, 0, MAX_BUF_SIZE);
        int len = recvfrom(sockfd, buffer, MAX_BUF_SIZE, 0, (struct sockaddr *)&clientaddr, &clientaddr_len);

        int idMessage = buffer[0];

        switch (idMessage)
        {
        case 0:
            size_t userLen = *(buffer + 1);
            size_t passLen = *(buffer + 2);
            char *username = malloc(userLen + 1);

            char *password = malloc(passLen + 1);

            memcpy(username, buffer + 3, userLen);
            username[userLen] = '\0';
            memcpy(password, buffer + 3 + userLen, passLen);
            password[passLen] = '\0';

            if (!encontrarCliente(clientes, username))
            {
                Client newClient;
                newClient.active = 1;
                newClient.address = clientaddr;
                newClient.id = idGeral;
                newClient.ultimo_escritor = -1;
                newClient.falarNoGrupo = 0;

                newClient.name = malloc(userLen + 1);
                newClient.palavraPasse = malloc(passLen + 1);
                strncpy(newClient.name, username, userLen);
                newClient.name[userLen] = '\0';
                strncpy(newClient.palavraPasse, password, passLen);
                newClient.palavraPasse[passLen] = '\0';

                memset(newClient.bufferReceive, 0, sizeof(newClient.bufferReceive));
                memset(newClient.bufferSent, 0, sizeof(newClient.bufferSent));

                clientes[idGeral] = newClient;

                idGeral++;

                memset(buffer, 0, MAX_BUF_SIZE);
                char *response_buffer = malloc(1);
                *response_buffer = (char)1;

                ficheiroRegisto(username, password);

                sendto(sockfd, response_buffer, 1, 0, (struct sockaddr *)&clientaddr, clientaddr_len);

                free(response_buffer);
                free(username);
                free(password);
            }
            else
            {
                memset(buffer, 0, MAX_BUF_SIZE);
                char *response_buffer = malloc(1);
                *response_buffer = (char)0;

                sendto(sockfd, response_buffer, 1, 0, (struct sockaddr *)&clientaddr, clientaddr_len);
                free(response_buffer);
            }
            break;

        case 1:

            size_t userLen2 = *(buffer + 1);
            size_t passLen2 = *(buffer + 2);
            char *username2 = malloc(userLen2 + 1);
            char *password2 = malloc(passLen2 + 1);

            memcpy(username2, buffer + 3, userLen2);
            username2[userLen2] = '\0';
            memcpy(password2, buffer + 3 + userLen2, passLen2);
            password2[passLen2] = '\0';

            if (encontrarCliente(clientes, username2))
            {
                int id = devolverIdCliente(clientes, username2);
                if (strcmp(clientes[id].palavraPasse, password2) == 0)
                {
                    clientes[id].address = clientaddr;
                    clientes[id].active = 1;
                    clientes[id].ultimo_escritor = -1;
                    size_t buffer_len = 1;
                    char *buffer = malloc(buffer_len);
                    *buffer = (char)1;

                    sendto(sockfd, buffer, buffer_len, 0, (struct sockaddr *)&clientaddr, clientaddr_len);
                    free(buffer);
                }
                else
                {
                    char *response_buffer = malloc(1);
                    *response_buffer = (char)0;

                    sendto(sockfd, response_buffer, 1, 0, (struct sockaddr *)&clientaddr, clientaddr_len);
                    free(response_buffer);
                }
            }
            else
            {

                char *response_buffer = malloc(1);
                *response_buffer = (char)0;

                sendto(sockfd, response_buffer, 1, 0, (struct sockaddr *)&clientaddr, clientaddr_len);
                free(response_buffer);
            }
            free(username2);
            free(password2);

            break;

        case 2:
        {
            size_t msgLen = (unsigned char)buffer[1];

            strcat(clientes[getClientByAddress(clientaddr)].bufferReceive, buffer);
            *(clientes[getClientByAddress(clientaddr)].bufferReceive + strlen(clientes[getClientByAddress(clientaddr)].bufferReceive)) = '\0';
            clientes[getClientByAddress(clientaddr)].indiceReceive += len;

            sendMessageToEveryone(buffer + 2, msgLen, sockfd, clientaddr, clientaddr_len);
            break;
        }
        case 3:
        {
            int id = getClientByAddress(clientaddr);
            clientes[id].active = 0;
            char temp[] = "\n ";
            char *name = clientes[id].name;
            char mensagem[] = " desconectou-se...\n";
            strcat(temp, name);
            strcat(temp, mensagem);

            clientes[id].bufferReceive[0] = '\0';
            clientes[id].bufferSent[0] = '\0';
            clientes[id].indiceSent = 0;
            clientes[id].indiceReceive = 0;

            sendMessageToEveryoneLessMe(temp, strlen(temp), sockfd, clientaddr, clientaddr_len);
            printf("cliente encerrado com sucesso\n");
            break;
        }
        case 4:
        {

            char *message = showActiveClients();

            sendto(sockfd, message, strlen(message), 0, (const struct sockaddr *)&clientaddr, clientaddr_len);
            free(message);
            break;
        }
        case 5:
        {
            int messageSize = strlen(buffer);
            int nomeDoGrupoLen = *(buffer + 1);
            int numOfMembers = *(buffer + 2);

            char *nomeDoGrupo = malloc(nomeDoGrupoLen + 1);
            memcpy(nomeDoGrupo, buffer + 3, nomeDoGrupoLen);
            nomeDoGrupo[nomeDoGrupoLen] = '\0';

            bool acabarSwitch = false;

            for (int i = 0; i < idGrupos; i++)
            {
                if (strcmp(grupos[i].nomeDoGrupo, nomeDoGrupo) == 0)
                {
                    char message[] = "Já existe um grupo com esse nome, troque";

                    sendto(sockfd, message, strlen(message) + 1, 0, (struct sockaddr *)&clientaddr, clientaddr_len);
                    acabarSwitch = true;
                }
            }
            if (acabarSwitch)
            {

                break;
            }

            char *lengthOfClients = malloc(numOfMembers);
            for (int i = 0; i < numOfMembers; i++)
            {
                lengthOfClients[i] = *(buffer + 3 + nomeDoGrupoLen + i);
            }

            char grupo[numOfMembers][30];
            int k = 3 + numOfMembers + nomeDoGrupoLen;

            for (int i = 0; i < numOfMembers; i++)
            {
                int tamanhoParaLer = lengthOfClients[i];
                memcpy(grupo[i], (buffer + k), tamanhoParaLer);
                grupo[i][tamanhoParaLer] = '\0';
                k++;
                k += tamanhoParaLer;
            }

            for (int i = 0; i < numOfMembers; i++)
            {
                if (devolverIdCliente(clientes, grupo[i]) == -1)
                {
                    char message[] = "Algum utilizador digitado nao se encontra na lista de utilizadores registados";

                    sendto(sockfd, message, strlen(message) + 1, 0, (struct sockaddr *)&clientaddr, clientaddr_len);
                    acabarSwitch = true;
                    break;
                }
            }

            if (acabarSwitch)
            {
                break;
            }

            FILE *grupoficheiro;
            grupoficheiro = fopen("Grupos.txt", "a");

            fprintf(grupoficheiro, "%s\n", nomeDoGrupo);

            fprintf(grupoficheiro, "%d\n", numOfMembers);

            fprintf(grupoficheiro, "%s ", clientes[getClientByAddress(clientaddr)].name);

            for (int i = 0; i < numOfMembers; i++)
            {
                if (strcmp(grupo[i], clientes[getClientByAddress(clientaddr)].name) != 0)
                {
                    fprintf(grupoficheiro, "%s ", grupo[i]);
                }
            }
            fprintf(grupoficheiro, "\n.\n");
            fclose(grupoficheiro);

            Grupo grupoTemp;
            grupoTemp.id = idGrupos;

            grupoTemp.nomeDoGrupo = malloc(nomeDoGrupoLen + 1);
            memcpy(grupoTemp.nomeDoGrupo, nomeDoGrupo, nomeDoGrupoLen);
            grupoTemp.nomeDoGrupo[nomeDoGrupoLen] = '\0';

            grupoTemp.numDeClientes = numOfMembers;

            int idDoLider = getClientByAddress(clientaddr);
            grupoTemp.liderDoGrupo = idDoLider;

            grupoTemp.membrosDoGrupo = malloc(numOfMembers * sizeof(Client *));
            for (int i = 0; i < numOfMembers; i++)
            {
                grupoTemp.membrosDoGrupo[i] = devolverClient(clientes, grupo[i]);
            }

            grupos[idGrupos] = grupoTemp;
            idGrupos++;

            char message[] = "Grupo criado com sucesso";

            sendto(sockfd, message, strlen(message) + 1, 0, (struct sockaddr *)&clientaddr, clientaddr_len);

            char primeira[] = "\n";
            char *temporaria = clientes[getClientByAddress(clientaddr)].name;
            char messagem[] = " adicionou-te a este grupo: ";
            char *grupname = grupoTemp.nomeDoGrupo;

            strcat(primeira, temporaria);
            strcat(primeira, messagem);
            strcat(primeira, grupname);
            sendMessageToGroupLessMe(primeira, strlen(primeira), sockfd, clientaddr, clientaddr_len, grupoTemp.nomeDoGrupo);

            free(nomeDoGrupo);
            free(lengthOfClients);

            break;
        }
        case 6:
        {

            int lenghtNomeDoGrupo = buffer[1];
            int mensageSize = buffer[2];

            char *nomeGrupo = malloc(lenghtNomeDoGrupo + 1);
            memcpy(nomeGrupo, buffer + 3, lenghtNomeDoGrupo);
            *(nomeGrupo + lenghtNomeDoGrupo) = '\0';

            char *messagem = malloc(mensageSize + 1);
            memcpy(messagem, buffer + 3 + lenghtNomeDoGrupo, mensageSize);
            *(messagem + mensageSize) = '\0';

            size_t msgLen = buffer[2];
            int pertence = 0;
            int idGrupo = encontrar_Id_group(nomeGrupo);
            if (idGrupo == -1)
            {
                char *mensagemErro = "Este grupo não existe";
                size_t ErroLen = strlen(mensagemErro) + 1;

                sendto(sockfd, mensagemErro, ErroLen, 0, (struct sockaddr *)&clientaddr, clientaddr_len);
                break;
            }
            Grupo atual = grupos[idGrupo];
            Client **grupo = atual.membrosDoGrupo;

            int n = getClientByAddress(clientaddr);
            char *mensagemErro = "Não pertence a este grupo, irá voltar a enviar mensagens para o chat geral";
            size_t ErroLen = strlen(mensagemErro) + 1;

            for (int i = 0; i < atual.numDeClientes; i++)
            {
                if (n == grupo[i]->id)
                {

                    strcat(clientes[getClientByAddress(clientaddr)].bufferReceive, buffer);
                    *(clientes[getClientByAddress(clientaddr)].bufferReceive + strlen(clientes[getClientByAddress(clientaddr)].bufferReceive)) = '\0';
                    clientes[getClientByAddress(clientaddr)].indiceReceive += len;

                    sendMessageToGroup(messagem, msgLen, sockfd, clientaddr, clientaddr_len, nomeGrupo);
                    pertence = 1;
                    break;
                }
            }

            if (pertence == 0)
            {

                sendto(sockfd, mensagemErro, ErroLen, 0, (struct sockaddr *)&clientaddr, clientaddr_len);
            }

            break;
        }
        case 7:
        {
            int nomeDoClienteLen = *(buffer + 1);
            int nomeDoGrupoLen = *(buffer + 2);

            char *nomeDoCliente = malloc(nomeDoClienteLen + 1);
            char *nomeDoGrupo = malloc(nomeDoGrupoLen + 1);

            memcpy(nomeDoCliente, buffer + 3, nomeDoClienteLen);
            *(nomeDoCliente + nomeDoClienteLen) = '\0';
            memcpy(nomeDoGrupo, buffer + 3 + nomeDoClienteLen, nomeDoGrupoLen);
            *(nomeDoGrupo + nomeDoGrupoLen) = '\0';

            int idGrupoEmCausa = encontrar_Id_group(nomeDoGrupo);
            int idCliente = devolverIdCliente(clientes, nomeDoCliente);

            if (idGrupoEmCausa != -1 && grupos[idGrupoEmCausa].liderDoGrupo == getClientByAddress(clientaddr))
            {
                if (group_contains_client(idCliente, grupos[idGrupoEmCausa]) == 1)
                {
                    removeClient(sockfd, idCliente, grupos[idGrupoEmCausa]);
                }
                else
                {
                    break;
                }
            }
            else
            {

                break;
            }
            free(nomeDoCliente);
            free(nomeDoGrupo);
            atualizarGrupos();
            break;
        }
        case 8:
        {
            int nomeDoGrupoLen = *(buffer + 1);

            char *nomeDoGrupo = malloc(nomeDoGrupoLen);

            memcpy(nomeDoGrupo, buffer + 2, nomeDoGrupoLen);
            *(nomeDoGrupo + nomeDoGrupoLen) = '\0';

            int idGrupoEmCausa = encontrar_Id_group(nomeDoGrupo);

            if (idGrupoEmCausa != -1 && grupos[idGrupoEmCausa].liderDoGrupo == getClientByAddress(clientaddr))
            {
                removeGroup(grupos, grupos[idGrupoEmCausa], sockfd, clientaddr, clientaddr_len, nomeDoGrupo);
            }

            atualizarGrupos();
            free(nomeDoGrupo);
            break;
        }
        case 9:
        {
            int idCliente = getClientByAddress(clientaddr);
            size_t tamanhoMaximoDeMensagem = idGrupos * 30 + 62;
            char *gruposInseridos = malloc(tamanhoMaximoDeMensagem);
            memset(gruposInseridos, 0, idGrupos * 30);
            strcat(gruposInseridos, "Pertence aos seguintes grupos :");

            for (int i = 0; i < idGrupos; i++)
            {
                if (group_contains_client(idCliente, grupos[i]) == 1)
                {
                    strcat(gruposInseridos, grupos[i].nomeDoGrupo);
                    strcat(gruposInseridos, " ");
                }
            }

            sendto(sockfd, gruposInseridos, strlen(gruposInseridos), 0, (struct sockaddr *)&clientaddr, clientaddr_len);
            free(gruposInseridos);
            break;
        }
        case 10:
        {

            char aviso[] = "Um cliente esta a enviar um ficheiro.";
            char tellMeFile[] = "Indique o nome do ficheiro que quer enviar:";

            pthread_t threadTCP;

            pthread_create(&threadTCP, NULL, servidorTCP, NULL);

            sendto(sockfd, tellMeFile, strlen(tellMeFile), 0, (struct sockaddr *)&clientaddr, clientaddr_len);
            while (ficheiroRecebido == false)
            {
            }

            sendMessageToEveryoneLessMe(aviso, strlen(aviso), sockfd, clientaddr, clientaddr_len);
            ficheiroRecebido = false;

            break;
        }
        case 11:
        {
            unsigned int tamanhoBuffer = (unsigned char)*(buffer + 1);

            char *comparar = malloc(tamanhoBuffer + 1);
            memcpy(comparar, buffer + 2, tamanhoBuffer);
            comparar[tamanhoBuffer] = '\0';

            unsigned char valor = buffer[1];
            unsigned int indice_sent_recebido = (unsigned int)valor - 1;

            if (indice_sent_recebido == clientes[getClientByAddress(clientaddr)].indiceSent - 1)
            {
            }
            else
            {
                char aviso[] = "AVISO : houve perda de pacotes";
                int tamanhoDoAviso = strlen(aviso);
                char *mensagem = malloc(tamanhoDoAviso + 2);
                *(mensagem) = (char)77;
                *(mensagem + 1) = (char)tamanhoDoAviso;
                memcpy(mensagem + 2, aviso, strlen(aviso));
                sendto(sockfd, mensagem, tamanhoDoAviso + 2, 0, (struct sockaddr *)&clientaddr, clientaddr_len);
            }

            memset(clientes[getClientByAddress(clientaddr)].bufferSent, 0, sizeof(clientes[getClientByAddress(clientaddr)].bufferSent));
            clientes[getClientByAddress(clientaddr)].indiceSent = 1;
            free(comparar);
            break;
        }
        case 12:
        {
            unsigned int tamanhoBuffer = (unsigned char)*(buffer + 1);
            char *comparar = malloc(tamanhoBuffer + 1);
            memcpy(comparar, buffer + 2, tamanhoBuffer);

            unsigned char valor = buffer[1];
            unsigned int indice_Receive_recebido = (unsigned int)valor - 1;

            comparar[tamanhoBuffer] = '\0';

            if (indice_Receive_recebido == clientes[getClientByAddress(clientaddr)].indiceReceive)
            {
            }
            else
            {
                char aviso[] = "AVISO : houve perda de pacotes";
                int tamanhoDoAviso = strlen(aviso);
                char *mensagem = malloc(tamanhoDoAviso + 2);
                *(mensagem) = (char)77;
                *(mensagem + 1) = (char)tamanhoDoAviso;
                memcpy(mensagem + 2, aviso, strlen(aviso));
                sendto(sockfd, mensagem, tamanhoDoAviso + 2, 0, (struct sockaddr *)&clientaddr, clientaddr_len);
            }

            memset(clientes[getClientByAddress(clientaddr)].bufferReceive, 0, sizeof(clientes[getClientByAddress(clientaddr)].bufferReceive));
            clientes[getClientByAddress(clientaddr)].indiceReceive = 0;
            free(comparar);
            break;
        }
        }
        memset(buffer, 0, sizeof(buffer));
    }
    close(sockfd);

    return 0;
}
