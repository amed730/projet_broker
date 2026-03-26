#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <arpa/inet.h>

#define PORT 8080
#define BUFFER_SIZE 1024

int main() {
    int sock = 0;
    struct sockaddr_in serv_addr;
    char buffer[BUFFER_SIZE] = {0};

    // 1. Création de la socket
    if ((sock = socket(AF_INET, SOCK_STREAM, 0)) < 0) {
        printf("\n Erreur : Création de la socket a échoué \n");
        return -1;
    }

    serv_addr.sin_family = AF_INET;
    serv_addr.sin_port = htons(PORT);

    // 2. Définition de l'adresse du serveur (localhost car on teste sur la même machine)
    if (inet_pton(AF_INET, "127.0.0.1", &serv_addr.sin_addr) <= 0) {
        printf("\n Erreur : Adresse invalide ou non supportée \n");
        return -1;
    }

    // 3. Connexion au serveur Broker
    if (connect(sock, (struct sockaddr *)&serv_addr, sizeof(serv_addr)) < 0) {
        printf("\n Erreur : Connexion au Broker a échoué \n");
        return -1;
    }

    // 4. Lecture et affichage du message de bienvenue envoyé par le serveur
    int valread = read(sock, buffer, BUFFER_SIZE);
    if (valread > 0) {
        printf("%s", buffer);
    }

    // On ferme la connexion immédiatement pour cette étape 1
    close(sock);
    return 0;
}