#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <arpa/inet.h>

#define PORT 8080
#define BUFFER_SIZE 1024
#define NB_PRODUITS 3

typedef struct {
    char nom[20];
    int quantite;
} ProduitClient;

float mes_fonds = 5000.00;
ProduitClient mon_portefeuille[NB_PRODUITS] = {
    {"EUR/USD", 0},
    {"GBP/JPY", 0},
    {"USD/CAD", 0}
};

// Fonction pour trouver l'index d'un produit dans le tableau
int trouver_produit(const char *nom_produit) {
    for (int i = 0; i < NB_PRODUITS; i++) {
        if (strcmp(mon_portefeuille[i].nom, nom_produit) == 0) {
            return i;
        }
    }
    return -1;
}

void afficher_portefeuille() {
    printf("\n--- MON PORTEFEUILLE ---\n");
    printf("Fonds disponibles : %.2f $\n", mes_fonds);
    for (int i = 0; i < NB_PRODUITS; i++) {
        printf("- %s : %d actions\n", mon_portefeuille[i].nom, mon_portefeuille[i].quantite);
    }
    printf("------------------------\n");
}

int main() {
    int sock = 0;
    struct sockaddr_in serv_addr;
    char buffer[BUFFER_SIZE] = {0};
    char input[BUFFER_SIZE] = {0};

    if ((sock = socket(AF_INET, SOCK_STREAM, 0)) < 0) {
        printf("\n Erreur : Création de la socket a échoué \n");
        return -1;
    }

    serv_addr.sin_family = AF_INET;
    serv_addr.sin_port = htons(PORT);

    if (inet_pton(AF_INET, "127.0.0.1", &serv_addr.sin_addr) <= 0) {
        printf("\n Erreur : Adresse invalide ou non supportée \n");
        return -1;
    }

    if (connect(sock, (struct sockaddr *)&serv_addr, sizeof(serv_addr)) < 0) {
        printf("\n Erreur : Connexion au Broker a échoué \n");
        return -1;
    }

    int valread = read(sock, buffer, BUFFER_SIZE);
    if (valread > 0) {
        printf("%s", buffer);
    }

    while (1) {
        memset(buffer, 0, BUFFER_SIZE);
        memset(input, 0, BUFFER_SIZE);

        fgets(input, BUFFER_SIZE, stdin);
        input[strcspn(input, "\n")] = 0;

        if (strcmp(input, "PORT") == 0) {
            afficher_portefeuille();
            printf("> ");
            continue;
        }

        // --- NOUVEAU : Vérification locale (Robustesse) ---
        char cmd[20], prod[20];
        int qte = 0;
        
        // On découpe ce que l'utilisateur a tapé pour l'analyser
        if (sscanf(input, "%19s %19s %d", cmd, prod, &qte) == 3) {
            if (strcmp(cmd, "VENTE") == 0) {
                int idx = trouver_produit(prod);
                if (idx == -1) {
                    printf("Erreur locale : Produit inconnu.\n> ");
                    continue;
                }
                if (mon_portefeuille[idx].quantite < qte) {
                    printf("Erreur locale : Tu ne peux pas vendre %d %s, tu n'en as que %d.\n> ", 
                           qte, prod, mon_portefeuille[idx].quantite);
                    continue; // On bloque l'envoi, on retourne au début de la boucle
                }
            }
        }

        send(sock, input, strlen(input), 0);

        if (strcmp(input, "QUIT") == 0) {
            printf("Déconnexion...\n");
            break;
        }

        valread = read(sock, buffer, BUFFER_SIZE);
        if (valread > 0) {
            printf("%s", buffer);

            // --- NOUVEAU : Mise à jour du portefeuille après la réponse du serveur ---
            if (strncmp(buffer, "Succès : Vous avez acheté", 25) == 0) {
                float cout;
                // On récupère le prix exact calculé par le serveur
                sscanf(buffer, "Succès : Vous avez acheté %*d %*s pour %f", &cout);
                int idx = trouver_produit(prod);
                if (idx != -1) {
                    mon_portefeuille[idx].quantite += qte;
                    mes_fonds -= cout;
                }
            } 
            else if (strncmp(buffer, "Succès : Vous avez vendu", 24) == 0) {
                float gain;
                sscanf(buffer, "Succès : Vous avez vendu %*d %*s au Broker pour %f", &gain);
                int idx = trouver_produit(prod);
                if (idx != -1) {
                    mon_portefeuille[idx].quantite -= qte;
                    mes_fonds += gain;
                }
            }
        }
    }

    close(sock);
    return 0;
}