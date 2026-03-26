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

// --- NOUVEAU : Fonction pour lire le prix d'un produit dans le texte du serveur ---
float extraire_prix(char *buffer_info, const char *produit) {
    char *pos = strstr(buffer_info, produit);
    if (pos != NULL) {
        char *pos_prix = strstr(pos, "Prix = ");
        if (pos_prix != NULL) {
            float prix;
            sscanf(pos_prix, "Prix = %f", &prix);
            return prix;
        }
    }
    return -1.0;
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
        printf("(Bonus) Mode Auto : AUTO_ACHAT <Prod> <Qte> <Prix Max> | AUTO_VENTE <Prod> <Qte> <Prix Min>\n> ");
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

        char cmd[20], prod[20];
        int qte = 0;
        float prix_cible = 0.0;
        
        // --- NOUVEAU : Interception des commandes AUTO (4 paramètres) ---
        if (sscanf(input, "%19s %19s %d %f", cmd, prod, &qte, &prix_cible) == 4 && 
           (strcmp(cmd, "AUTO_ACHAT") == 0 || strcmp(cmd, "AUTO_VENTE") == 0)) {
            
            // Vérifications locales de base
            int idx = trouver_produit(prod);
            if (idx == -1) {
                printf("Erreur locale : Produit inconnu.\n> ");
                continue;
            }
            if (strcmp(cmd, "AUTO_VENTE") == 0 && mon_portefeuille[idx].quantite < qte) {
                printf("Erreur locale : Tu n'as pas assez d'actions pour programmer cette vente.\n> ");
                continue;
            }

            printf("[MODE AUTO] Surveillance du %s déclenchée. Cible : %.4f $\n", prod, prix_cible);
            
            int condition_remplie = 0;
            while (!condition_remplie) {
                // 1. Demander les infos au serveur
                send(sock, "INFO", 4, 0);
                memset(buffer, 0, BUFFER_SIZE);
                read(sock, buffer, BUFFER_SIZE);
                
                // 2. Extraire le prix actuel
                float prix_actuel = extraire_prix(buffer, prod);
                printf("... Prix actuel : %.4f $ ", prix_actuel);
                
                // 3. Vérifier si on achète ou on vend
                if (strcmp(cmd, "AUTO_ACHAT") == 0 && prix_actuel <= prix_cible) {
                    printf("-> DÉCLENCHEMENT DE L'ACHAT !\n");
                    sprintf(input, "ACHAT %s %d", prod, qte); // On transforme l'input en commande classique
                    condition_remplie = 1;
                } 
                else if (strcmp(cmd, "AUTO_VENTE") == 0 && prix_actuel >= prix_cible) {
                    printf("-> DÉCLENCHEMENT DE LA VENTE !\n");
                    sprintf(input, "VENTE %s %d", prod, qte); // On transforme l'input en commande classique
                    condition_remplie = 1;
                } 
                else {
                    printf("-> On patiente...\n");
                    sleep(2); // On attend 2 secondes pour ne pas spammer le serveur
                }
            }
            // Ici, on a remplacé l'input par "ACHAT..." ou "VENTE...". 
            // Le programme va continuer juste en dessous et envoyer ça au serveur !
        }
        
        // Sinon, interception classique (3 paramètres) pour vérifier la robustesse d'une vente normale
        else if (sscanf(input, "%19s %19s %d", cmd, prod, &qte) == 3 && strcmp(cmd, "VENTE") == 0) {
            int idx = trouver_produit(prod);
            if (idx != -1 && mon_portefeuille[idx].quantite < qte) {
                printf("Erreur locale : Tu ne peux pas vendre %d %s, tu n'en as que %d.\n> ", 
                       qte, prod, mon_portefeuille[idx].quantite);
                continue;
            }
        }

        // On envoie la commande (classique ou générée par le Mode Auto)
        send(sock, input, strlen(input), 0);

        if (strcmp(input, "QUIT") == 0) {
            printf("Déconnexion...\n");
            break;
        }

        valread = read(sock, buffer, BUFFER_SIZE);
        if (valread > 0) {
            printf("%s", buffer);

            // Mise à jour du portefeuille
            if (strncmp(buffer, "Succès : Vous avez acheté", 25) == 0) {
                float cout;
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