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
    char input[BUFFER_SIZE] = {0}; // Nouveau : pour stocker ce que tu tapes

    // 1. Création de la socket
    if ((sock = socket(AF_INET, SOCK_STREAM, 0)) < 0) {
        printf("\n Erreur : Création de la socket a échoué \n");
        return -1;
    }

    serv_addr.sin_family = AF_INET;
    serv_addr.sin_port = htons(PORT);

    // 2. Définition de l'adresse du serveur
    if (inet_pton(AF_INET, "127.0.0.1", &serv_addr.sin_addr) <= 0) {
        printf("\n Erreur : Adresse invalide ou non supportée \n");
        return -1;
    }

    // 3. Connexion
    if (connect(sock, (struct sockaddr *)&serv_addr, sizeof(serv_addr)) < 0) {
        printf("\n Erreur : Connexion au Broker a échoué \n");
        return -1;
    }

    // 4. Message de bienvenue
    int valread = read(sock, buffer, BUFFER_SIZE);
    if (valread > 0) {
        printf("%s", buffer);
    }

    // --- NOUVEAU : Boucle d'interaction ---
    while (1) {
        memset(buffer, 0, BUFFER_SIZE);
        memset(input, 0, BUFFER_SIZE);

        // Lire ce que tu tapes au clavier
        fgets(input, BUFFER_SIZE, stdin);
        input[strcspn(input, "\n")] = 0; // Nettoyer le saut de ligne de la touche Entrée

        // Envoyer ta commande au serveur
        send(sock, input, strlen(input), 0);

        // Si tu tapes QUIT, on casse la boucle pour arrêter le programme
        if (strcmp(input, "QUIT") == 0) {
            printf("Déconnexion...\n");
            break;
        }

        // Lire la réponse du serveur et l'afficher
        valread = read(sock, buffer, BUFFER_SIZE);
        if (valread > 0) {
            printf("%s", buffer);
        }
    }

    close(sock);
    return 0;
}