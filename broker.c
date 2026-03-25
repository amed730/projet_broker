#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <arpa/inet.h>
#include <sys/socket.h>
#include <pthread.h>
#include <time.h>

#define PORT 8080
#define MAX_CLIENTS 10
#define BUFFER_SIZE 1024
#define NB_PRODUITS 3

pthread_mutex_t log_mutex = PTHREAD_MUTEX_INITIALIZER;
pthread_mutex_t marche_mutex = PTHREAD_MUTEX_INITIALIZER;

float fonds_broker = 100000.00;

typedef struct {
    char nom[20];
    float prix;
    int quantite_dispo;
} Produit;

Produit marche[NB_PRODUITS] = {
    {"EUR/USD", 1.0520, 1000},
    {"GBP/JPY", 190.50, 500},
    {"USD/CAD", 1.3540, 800}
};

void ecrire_log(const char *action, int socket_client) {
    pthread_mutex_lock(&log_mutex);
    FILE *fichier = fopen("broker.log", "a");
    if (fichier != NULL) {
        time_t t = time(NULL);
        struct tm *tm = localtime(&t);
        fprintf(fichier, "[%02d:%02d:%02d] Client (Socket %d) : %s\n", tm->tm_hour, tm->tm_min, tm->tm_sec, socket_client, action);
        printf("[%02d:%02d:%02d] Client (Socket %d) : %s\n", tm->tm_hour, tm->tm_min, tm->tm_sec, socket_client, action);
        fclose(fichier);
    }
    pthread_mutex_unlock(&log_mutex);
}

void *gerer_client(void *socket_desc) {
    int sock = *(int*)socket_desc;
    int valread;
    char buffer[BUFFER_SIZE] = {0};
    
    ecrire_log("Connexion établie", sock);
    
    char *msg_bienvenue = "=== Bienvenue sur le Broker ===\nCommandes : INFO | ACHAT <Produit> <Qte> | VENTE <Produit> <Qte> | QUIT\n> ";
    send(sock, msg_bienvenue, strlen(msg_bienvenue), 0);

    while ((valread = read(sock, buffer, BUFFER_SIZE)) > 0) {
        buffer[strcspn(buffer, "\r\n")] = 0;
        
        char commande[20] = {0}, produit_demande[20] = {0};
        int quantite = 0;

        if (strcmp(buffer, "QUIT") == 0) {
            ecrire_log("Demande de déconnexion (QUIT)", sock);
            break;
        } 
        else if (strcmp(buffer, "INFO") == 0) {
            ecrire_log("A demandé les INFOs du marché", sock);
            char reponse[BUFFER_SIZE] = "=== ÉTAT DU MARCHÉ ===\n";
            char ligne[100];
            
            pthread_mutex_lock(&marche_mutex);
            snprintf(ligne, sizeof(ligne), "Fonds actuels du Broker : %.2f $\n------------------------\n", fonds_broker);
            strcat(reponse, ligne);

            for (int i = 0; i < NB_PRODUITS; i++) {
                snprintf(ligne, sizeof(ligne), "- %s : Prix = %.4f | Quantité dispo = %d\n", 
                         marche[i].nom, marche[i].prix, marche[i].quantite_dispo);
                strcat(reponse, ligne);
            }
            pthread_mutex_unlock(&marche_mutex);
            
            strcat(reponse, "> ");
            send(sock, reponse, strlen(reponse), 0);
        }
        else if (sscanf(buffer, "%19s %19s %d", commande, produit_demande, &quantite) == 3) {
            char reponse[BUFFER_SIZE];
            int produit_trouve = -1;

            for (int i = 0; i < NB_PRODUITS; i++) {
                if (strcmp(marche[i].nom, produit_demande) == 0) {
                    produit_trouve = i;
                    break;
                }
            }

            if (produit_trouve == -1) {
                snprintf(reponse, sizeof(reponse), "Erreur : Le produit %s n'existe pas.\n> ", produit_demande);
            } 
            else if (strcmp(commande, "ACHAT") == 0) {
                pthread_mutex_lock(&marche_mutex);
                
                if (marche[produit_trouve].quantite_dispo >= quantite && quantite > 0) {
                    float cout_transaction = quantite * marche[produit_trouve].prix;
                    marche[produit_trouve].quantite_dispo -= quantite;
                    fonds_broker += cout_transaction; 
                    
                    // --- NOUVEAU : Le prix AUGMENTE car la demande est forte ---
                    float impact = quantite * 0.0005; // 0.05% par unité
                    marche[produit_trouve].prix *= (1.0 + impact);
                    
                    snprintf(reponse, sizeof(reponse), "Succès : Vous avez acheté %d %s pour %.2f $.\nNouveau prix du %s : %.4f\n> ", 
                             quantite, produit_demande, cout_transaction, produit_demande, marche[produit_trouve].prix);
                    ecrire_log("Achat réussi (Prix augmenté)", sock);
                } else {
                    snprintf(reponse, sizeof(reponse), "Échec : Quantité insuffisante chez le Broker ou valeur invalide.\n> ");
                    ecrire_log("Achat échoué (Quantité Broker)", sock);
                }
                
                pthread_mutex_unlock(&marche_mutex);
            }
            else if (strcmp(commande, "VENTE") == 0) {
                pthread_mutex_lock(&marche_mutex);
                
                if (quantite > 0) {
                    float cout_transaction = quantite * marche[produit_trouve].prix;
                    
                    if (fonds_broker >= cout_transaction) {
                        fonds_broker -= cout_transaction; 
                        marche[produit_trouve].quantite_dispo += quantite;
                        
                        // --- NOUVEAU : Le prix BAISSE car l'offre afflue ---
                        float impact = quantite * 0.0005; 
                        marche[produit_trouve].prix *= (1.0 - impact);
                        
                        // Sécurité pour éviter un prix négatif ou nul
                        if (marche[produit_trouve].prix < 0.0001) {
                            marche[produit_trouve].prix = 0.0001;
                        }
                        
                        snprintf(reponse, sizeof(reponse), "Succès : Vous avez vendu %d %s au Broker pour %.2f $.\nNouveau prix du %s : %.4f\n> ", 
                                 quantite, produit_demande, cout_transaction, produit_demande, marche[produit_trouve].prix);
                        ecrire_log("Vente réussie (Prix diminué)", sock);
                    } else {
                        snprintf(reponse, sizeof(reponse), "Échec : Le Broker refuse la transaction (Fonds insuffisants : %.2f $ requis).\n> ", cout_transaction);
                        ecrire_log("Vente échouée (Fonds Broker insuffisants)", sock);
                    }
                } else {
                    snprintf(reponse, sizeof(reponse), "Échec : Quantité invalide.\n> ");
                }
                
                pthread_mutex_unlock(&marche_mutex);
            } 
            else {
                snprintf(reponse, sizeof(reponse), "Commande de trading non reconnue. Utilisez ACHAT ou VENTE.\n> ");
            }
            
            send(sock, reponse, strlen(reponse), 0);
        }
        else {
            char log_msg[BUFFER_SIZE + 50];
            snprintf(log_msg, sizeof(log_msg), "Commande inconnue : %s", buffer);
            ecrire_log(log_msg, sock);
            char *reponse = "Format incorrect. Tapez INFO, QUIT, ou ex: ACHAT EUR/USD 10\n> ";
            send(sock, reponse, strlen(reponse), 0);
        }
        memset(buffer, 0, BUFFER_SIZE);
    }

    if (valread == 0) {
        ecrire_log("Déconnexion inattendue", sock);
    }

    close(sock);
    free(socket_desc);
    pthread_exit(NULL);
}

int main() {
    int server_fd, new_socket;
    struct sockaddr_in address;
    int opt = 1;
    int addrlen = sizeof(address);

    if ((server_fd = socket(AF_INET, SOCK_STREAM, 0)) == 0) {
        perror("Erreur : Création de la socket a échoué");
        exit(EXIT_FAILURE);
    }
    if (setsockopt(server_fd, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt))) {
        perror("Erreur : setsockopt a échoué");
        exit(EXIT_FAILURE);
    }
    address.sin_family = AF_INET;
    address.sin_addr.s_addr = INADDR_ANY;
    address.sin_port = htons(PORT);

    if (bind(server_fd, (struct sockaddr *)&address, sizeof(address)) < 0) {
        perror("Erreur : Le bind a échoué");
        exit(EXIT_FAILURE);
    }
    if (listen(server_fd, MAX_CLIENTS) < 0) {
        perror("Erreur : Le listen a échoué");
        exit(EXIT_FAILURE);
    }

    printf("Broker démarré. En attente de connexions sur le port %d...\n", PORT);
    ecrire_log("Démarrage du serveur Broker", 0);

    while(1) {
        if ((new_socket = accept(server_fd, (struct sockaddr *)&address, (socklen_t*)&addrlen)) < 0) {
            perror("Erreur : L'accept a échoué");
            continue;
        }

        int *new_sock_ptr = malloc(sizeof(int));
        *new_sock_ptr = new_socket;

        pthread_t sn_thread;
        if (pthread_create(&sn_thread, NULL, gerer_client, (void*)new_sock_ptr) < 0) {
            perror("Erreur : Impossible de créer le thread");
            free(new_sock_ptr);
            close(new_socket);
            continue;
        }
        pthread_detach(sn_thread);
    }
    close(server_fd);
    return 0;
}