#include <stdio.h>                // Entrées/Sorties : indispensable pour fopen, printf, scanf
#include <stdlib.h>               // Gestion mémoire : indispensable pour malloc, free et exit(1)
#include <string.h>               // Manipulation de texte : indispensable pour strcmp (comparaison)
#include <ctype.h>                // Tests de caractères : indispensable pour isdigit (détecter les nombres)
#include "dictionnaire.h"         // Contient les types (TokenType) et les constantes (KW_ENTIER, etc.)

#define MAX_WORD_LENGTH 100       // Limite la taille des mots pour éviter les débordements de tampon (Buffer Overflow)

// =========================================================================
// STRUCTURES : Les briques de base (Listes Simplement Chaînées)
// =========================================================================

// Chaque mot du code source devient un "TokenNode"
typedef struct TokenNode {
    char lexeme[MAX_WORD_LENGTH]; // Le texte réel (ex: "x", "50", "si")
    TokenType type;               // Sa catégorie logique définie dans le dictionnaire
    int ligne;                    // Sauvegarde la ligne pour afficher "Erreur à la ligne X"
    struct TokenNode *suivant;    // Pointeur vers l'élément suivant (NULL si c'est le dernier)
} TokenNode;

// Chaque variable déclarée est stockée dans la "Table des Symboles"
typedef struct Symbole {
    char nom[MAX_WORD_LENGTH];    // Nom de la variable (identifiant unique)
    int valeur_entier;            // La valeur actuelle (notre compilateur ne gère que des entiers)
    struct Symbole *suivant;      // Pointeur pour chaîner les variables en mémoire
} Symbole;

// Variables globales : accessibles partout (Scanner -> Analyseur -> Exécuteur)
Symbole *table_symboles = NULL;   // Tête de la liste "Mémoire vive"
TokenNode *ma_liste_tokens = NULL; // Tête de la liste "Code analysé"

// =========================================================================
// UTILITAIRES : Gestion d'erreurs et Recherche
// =========================================================================

// Fonction CRITIQUE : Affiche l'erreur, l'écrit dans un fichier et STOPPE tout (exit 1)
void reportError(const char *phase, const char *msg, int line, const char *lex) {
    FILE *f = fopen("erreur.text", "a"); // Mode "a" (append) : ajoute à la fin sans effacer
    if (f != NULL) {
        fprintf(f, "[%s] Ligne %d | Jeton: '%s' | %s\n", phase, line, lex, msg);
        fclose(f);
    }
    printf("! ERREUR [%s] Ligne %d : %s (Jeton: '%s')\n", phase, line, msg, lex);
    exit(1); // Force l'arrêt : inutile de continuer si le code est faux
}

// Insertion en fin de liste : Garantit que les jetons sont dans l'ordre de lecture
void ajouterToken(char *lex, TokenType t, int lig) {
    TokenNode *nouveau = malloc(sizeof(TokenNode)); // Allocation dynamique sur le Tas (Heap)
    if(nouveau == NULL) return; // Sécurité si plus de RAM disponible
    strcpy(nouveau->lexeme, lex); // Copie du lexème vers le nouveau nœud
    nouveau->type = t;
    nouveau->ligne = lig;
    nouveau->suivant = NULL; // Initialise toujours le pointeur suivant à NULL

    if (ma_liste_tokens == NULL) {
        ma_liste_tokens = nouveau; // Premier jeton de la liste
    } else {
        TokenNode *temp = ma_liste_tokens;
        while (temp->suivant != NULL) temp = temp->suivant; // Parcours jusqu'au dernier nœud
        temp->suivant = nouveau; // Branche le nouveau nœud à la fin
    }
}

// Recherche Sémantique : Vérifie si une variable a déjà été créée
Symbole* trouverSymbole(const char* nom) {
    Symbole *courant = table_symboles;
    while (courant != NULL) {
        if (strcmp(courant->nom, nom) == 0) return courant; // Comparaison de chaînes (0 = identique)
        courant = courant->suivant; // Avance dans la liste
    }
    return NULL; // Retourne NULL si la variable est inconnue
}

// =========================================================================
// PHASE 1 : LE SCANNER (Découpage du texte)
// =========================================================================

void scanner() {
    FILE *f = fopen("text.h", "r"); // Lecture seule
    if (f == NULL) return;
    char buffer[MAX_WORD_LENGTH]; // Tampon pour accumuler les caractères d'un mot
    int buf_idx = 0, c, ligne = 1;

    while ((c = fgetc(f)) != EOF) { // Boucle de lecture caractère par caractère
        if (c == '\n') ligne++; // Détection manuelle des sauts de ligne

        // GESTION DES CHAÎNES : Tout ce qui est entre " " est un seul jeton
        if (c == '"') {
            buf_idx = 0;
            buffer[buf_idx++] = (char)c;
            while ((c = fgetc(f)) != '"' && c != EOF) {
                if (buf_idx < MAX_WORD_LENGTH - 1) buffer[buf_idx++] = (char)c;
            }
            buffer[buf_idx++] = '"';// 2ème guillemet
            buffer[buf_idx] = '\0'; // Fin de chaîne obligatoire en C
            ajouterToken(buffer, TYPE_CHAINE_LITERAL, ligne);
            buf_idx = 0; continue;
        }

        // DÉTECTION DES SÉPARATEURS : Espaces ou symboles spéciaux
        if (isspace(c) || strchr("();=+-*/><", c)) {
            if (buf_idx > 0) { // On a un mot complet dans le buffer
                buffer[buf_idx] = '\0';
                TokenType t = TYPE_IDENTIFIANT; // Par défaut, c'est une variable

                // Comparaison avec les mots-clés (DICTIONNAIRE)
                if (strcmp(buffer, KW_ENTIER) == 0) t = TYPE_ENTIER_KEY;
                else if (strcmp(buffer, KW_ECRIRE) == 0) t = TYPE_ECRIRE;
                else if (strcmp(buffer, KW_LIRE) == 0) t = TYPE_LIRE;
                else if (strcmp(buffer, KW_SI) == 0) t = TYPE_SI;
                else if (strcmp(buffer, KW_ALORS) == 0) t = TYPE_ALORS;
                else if (strcmp(buffer, KW_SINON) == 0) t = TYPE_SINON;
                else if (strcmp(buffer, KW_FINSI) == 0) t = TYPE_FINSI;
                else if (isdigit(buffer[0])) t = TYPE_ENTIER_LITERAL; // Si commence par un chiffre

                ajouterToken(buffer, t, ligne);
                buf_idx = 0;
            }
            // TRAITEMENT DES SYMBOLES UNIQUES (Parenthèses, opérateurs)
            if (strchr("();=+-*/><", c)) {
                char sym[2] = {(char)c, '\0'};
                TokenType t;
                if(c == '(') t = TYPE_PAREN_OUV; else if(c == ')') t = TYPE_PAREN_FER;
                else if(c == ';') t = TYPE_POINT_VIRGULE; else if(c == '=') t = TYPE_EGAL;
                else if(c == '+') t = TYPE_PLUS; else if(c == '-') t = TYPE_MOINS;
                else if(c == '*') t = TYPE_MULT; else if(c == '/') t = TYPE_DIV;
                else if(c == '>') t = TYPE_SUPERIEUR; else if(c == '<') t = TYPE_INFERIEUR;
                ajouterToken(sym, t, ligne);
            }
        } else {
            // Accumulation : On ajoute le caractère au mot en cours
            if(buf_idx < MAX_WORD_LENGTH - 1) buffer[buf_idx++] = (char)c;
        }
    }
    // On peut exrire les resultats dans le fichier (execution.txt)
    //tokenType temp = name_liste;
    //while (temp != NULL) {
        //fprintf(f_out, "%s\n", temp->lexeme,temp->type,temp->ligne); // On range les mots dans le fichier
       // temp = temp->suivant;
   // }
    fclose(f);
}

// =========================================================================
// PHASE 2 : ANALYSE SYNTAXIQUE (Vérification de la grammaire)
// =========================================================================

void analyse_syntaxique() {
    TokenNode *courant = ma_liste_tokens;
    while (courant != NULL) {
        int lig = courant->ligne;

        // --- CAS 1 : Déclaration (ex: entier x;) ---
        if (courant->type == TYPE_ENTIER_KEY) {
            courant = courant->suivant; // On attend le nom de la variable
            if (courant == NULL) reportError("SYNTAXE", "Nom de variable attendu", lig, "");

            courant = courant->suivant; // On attend le ';'
            if (courant == NULL || courant->type != TYPE_POINT_VIRGULE) {
                reportError("SYNTAXE", "';' manquant apres declaration", lig, courant ? courant->lexeme : "");
            }
        }

        // --- CAS 2 : Affectation (ex: x = 10; ou x = y + 5;) ---
      else if (courant->type == TYPE_IDENTIFIANT) {
    int lig = courant->ligne;
    courant = courant->suivant;

    if (courant != NULL && courant->type == TYPE_EGAL) {
        courant = courant->suivant;

        // On avance tant que ce n'est pas un ';'
        while (courant != NULL && courant->type != TYPE_POINT_VIRGULE) {
            // Sécurité : si on croise un mot-clé (ex: ecrire) avant le ';', c'est une erreur
            if (courant->type == TYPE_ECRIRE || courant->type == TYPE_LIRE || courant->type == TYPE_SI) {
                reportError("SYNTAXE", "';' manquant avant l'instruction suivante", lig, courant->lexeme);
            }
            courant = courant->suivant;
        }

        // CORRECTIF ICI : Si courant est NULL, c'est qu'on a fini le fichier sans voir de ';'
        if (courant == NULL) {
            reportError("SYNTAXE", "';' manquant en fin de fichier", lig, "FIN");
        }
    }
}

        // --- CAS 3 : Structure SI (ex: si x > 5 alors ... finsi) ---
        // Note : Le SI n'a pas de ';' après le 'alors', il se finit par 'finsi'
        else if (courant->type == TYPE_SI) {
            courant = courant->suivant; // V1
            if (courant == NULL) reportError("SYNTAXE", "V1 attendu", lig, "");

            courant = courant->suivant; // Opérateur
            if (courant == NULL || (courant->type != TYPE_SUPERIEUR && courant->type != TYPE_INFERIEUR && courant->type != TYPE_EGAL))
                reportError("SYNTAXE", "Comparateur attendu", lig, courant ? courant->lexeme : "");

            courant = courant->suivant; // V2
            if (courant == NULL) reportError("SYNTAXE", "V2 attendu", lig, "");

            courant = courant->suivant; // Alors
            if (courant == NULL || courant->type != TYPE_ALORS)
                reportError("SYNTAXE", "'alors' attendu", lig, courant ? courant->lexeme : "");
        }

        // --- CAS : ECRIRE (accepte "message" OU variable) ---
        else if (courant->type == TYPE_ECRIRE) {
            int lig = courant->ligne;

            courant = courant->suivant; // Attend '('
            if (courant == NULL || courant->type != TYPE_PAREN_OUV)
                reportError("SYNTAXE", "'(' attendue après ecrire", lig, "ecrire");

            courant = courant->suivant; // Attend contenu
            if (courant == NULL) reportError("SYNTAXE", "Contenu attendu", lig, "");

            // Vérification : Doit être soit une chaîne "..." soit une variable x
            if (courant->type != TYPE_CHAINE_LITERAL && courant->type != TYPE_IDENTIFIANT) {
                reportError("SYNTAXE", "ecrire() attend des guillemets ou une variable", lig, courant->lexeme);
            }

            courant = courant->suivant; // Attend ')'
            if (courant == NULL || courant->type != TYPE_PAREN_FER)
                reportError("SYNTAXE", "')' attendue", lig, "");

            courant = courant->suivant; // Attend ';'
            if (courant == NULL || courant->type != TYPE_POINT_VIRGULE)
                reportError("SYNTAXE", "';' attendu", lig, "");
        }

        // --- CAS : LIRE (accepte UNIQUEMENT une variable) ---
        else if (courant->type == TYPE_LIRE) {
            int lig = courant->ligne;

            courant = courant->suivant; // Attend '('
            if (courant == NULL || courant->type != TYPE_PAREN_OUV)
                reportError("SYNTAXE", "'(' attendue après lire", lig, "lire");

            courant = courant->suivant; // Attend contenu
            if (courant == NULL || courant->type != TYPE_IDENTIFIANT) {
                // ICI : On refuse TYPE_CHAINE_LITERAL car on ne peut pas lire dans un texte
                reportError("SYNTAXE", "lire() attend uniquement une variable (pas de guillemets)", lig, courant ? courant->lexeme : "");
            }

            courant = courant->suivant; // Attend ')'
            if (courant == NULL || courant->type != TYPE_PAREN_FER)
                reportError("SYNTAXE", "')' attendue", lig, "");

            courant = courant->suivant; // Attend ';'
            if (courant == NULL || courant->type != TYPE_POINT_VIRGULE)
                reportError("SYNTAXE", "';' attendu", lig, "");
        }

                // On passe à l'élément suivant pour continuer l'analyse
                if (courant != NULL) courant = courant->suivant;
            }
        }

// =========================================================================
// PHASE 3 : ANALYSE SÉMANTIQUE (Vérification du sens)
// =========================================================================

void analyse_semantique() {
    // On ne réinitialise pas la table ici si on veut garder les symboles
    // chargés durant l'analyse, mais ton code actuel reconstruit la table, ce qui est bien.
    table_symboles = NULL;
    TokenNode *courant = ma_liste_tokens;

    while (courant != NULL) {
        // CAS 1 : Déclaration (entier x;)
        if (courant->type == TYPE_ENTIER_KEY) {
            courant = courant->suivant; // Nom de la variable
            if (courant != NULL && trouverSymbole(courant->lexeme) != NULL) {
                reportError("SEMANTIQUE", "Variable deja declaree", courant->ligne, courant->lexeme);
            }

            // Ajout à la table des symboles
            Symbole *nouveau = malloc(sizeof(Symbole));
            strcpy(nouveau->nom, courant->lexeme);
            nouveau->valeur_entier = 0;
            nouveau->suivant = table_symboles;
            table_symboles = nouveau;
        }

        // CAS 2 : Utilisation d'une variable (x = 10, ecrire(x), etc.)
        else if (courant->type == TYPE_IDENTIFIANT) {
            // VERIFICATION : Est-ce que cet identifiant existe dans notre table ?
            if (trouverSymbole(courant->lexeme) == NULL) {
                reportError("SEMANTIQUE", "Variable non declaree ou guillemets manquants", courant->ligne, courant->lexeme);
            }
        }
        courant = courant->suivant;
    }
}

// =========================================================================
// PHASE 4 : EXÉCUTEUR (Le cœur du programme)
// =========================================================================

void executeur() {
    FILE *f_exec = fopen("execution.txt", "w"); // Ouvre le fichier de sortie en écriture
    if (f_exec == NULL) { // Si échec ouverture
        reportError("SYSTEM", "Impossible de créer execution.txt", 0, "");
        return;
    }

    TokenNode *courant = ma_liste_tokens; // On commence au premier jeton
    while (courant != NULL) { // Tant qu'il y a des instructions
        int lig = courant->ligne; // On garde la ligne actuelle

        // --- CAS : DECLARATION (entier x;) ---
        if (courant->type == TYPE_ENTIER_KEY) {
            while (courant != NULL && courant->type != TYPE_POINT_VIRGULE) {
                courant = courant->suivant; // Saute jusqu'au ';'
            }
            if (courant != NULL) courant = courant->suivant; // Saute le ';'
        }

        // --- CAS : AFFECTATION (x = 10;) ---
        else if (courant->type == TYPE_IDENTIFIANT && courant->suivant != NULL && courant->suivant->type == TYPE_EGAL) {
            Symbole *varDest = trouverSymbole(courant->lexeme); // Cherche la variable cible
            courant = courant->suivant->suivant; // Saute 'x' et '=' pour aller à la valeur

            int v1; // Valeur temporaire
            if (courant->type == TYPE_IDENTIFIANT) // Si c'est une variable (x = y)
                v1 = trouverSymbole(courant->lexeme)->valeur_entier;
            else v1 = atoi(courant->lexeme); // Si c'est un chiffre (x = 10)

            courant = courant->suivant; // Vérifie si calcul après (+, -, *, /)
            if (courant != NULL && (courant->type == TYPE_PLUS || courant->type == TYPE_MOINS || courant->type == TYPE_MULT || courant->type == TYPE_DIV)) {
                TokenType op = courant->type; // Garde l'opérateur
                courant = courant->suivant; // Va à la deuxième valeur
                int v2 = (courant->type == TYPE_IDENTIFIANT) ? trouverSymbole(courant->lexeme)->valeur_entier : atoi(courant->lexeme);

                if (op == TYPE_PLUS) v1 += v2; // Addition
                else if (op == TYPE_MOINS) v1 -= v2; // Soustraction
                else if (op == TYPE_MULT) v1 *= v2; // Multiplication
                else if (op == TYPE_DIV && v2 != 0) v1 /= v2; // Division (sécurisée)
                courant = courant->suivant; // Saute la deuxième valeur
            }
            varDest->valeur_entier = v1; // Met à jour la mémoire vive
            if (courant != NULL && courant->type == TYPE_POINT_VIRGULE) courant = courant->suivant; // Saute ';'
        }

        // --- CAS : ECRIRE ---
        else if (courant->type == TYPE_ECRIRE) {
            courant = courant->suivant->suivant; // Saute 'ecrire' et '('
            if (courant->type == TYPE_CHAINE_LITERAL) { // Si texte entre " "
                for (int i = 1; i < (int)strlen(courant->lexeme) - 1; i++) {
                    fprintf(f_exec, "%c", courant->lexeme[i]); // Écrit dans le fichier .txt
                }
                fprintf(f_exec, "\n"); // Nouvelle ligne dans fichier
            }
            else if (courant->type == TYPE_IDENTIFIANT) { // Si variable : ecrire(x)
                Symbole *s = trouverSymbole(courant->lexeme);
                if (s) fprintf(f_exec, "%d\n", s->valeur_entier); // Écrit la valeur
            }
            while (courant != NULL && courant->type != TYPE_POINT_VIRGULE) courant = courant->suivant; // Va au ';'
            if (courant != NULL) courant = courant->suivant; // Saute ';'
        }

        // --- CAS : LIRE ---
        else if (courant->type == TYPE_LIRE) {
            courant = courant->suivant->suivant; // Saute 'lire' et '('
            Symbole *s = trouverSymbole(courant->lexeme); // Variable cible
            if (s) {
                printf("Saisie pour %s : ", s->nom); // Demande à l'écran
                scanf("%d", &(s->valeur_entier)); // Lit au clavier
            }
            while (courant != NULL && courant->type != TYPE_POINT_VIRGULE) courant = courant->suivant;
            if (courant != NULL) courant = courant->suivant;
        }

        // --- CAS : SI ---
        else if (courant->type == TYPE_SI) {
            courant = courant->suivant; // Va sur V1
            int v1 = (courant->type == TYPE_IDENTIFIANT) ? trouverSymbole(courant->lexeme)->valeur_entier : atoi(courant->lexeme);
            courant = courant->suivant; // Opérateur
            TokenType op = courant->type;
            courant = courant->suivant; // V2
            int v2 = (courant->type == TYPE_IDENTIFIANT) ? trouverSymbole(courant->lexeme)->valeur_entier : atoi(courant->lexeme);

            int condition = (op == TYPE_SUPERIEUR) ? (v1 > v2) : (op == TYPE_INFERIEUR) ? (v1 < v2) : (v1 == v2);
            courant = courant->suivant; // Va sur 'alors'

            if (condition == 0) { // Si FAUX
                while (courant != NULL && courant->type != TYPE_SINON && courant->type != TYPE_FINSI)
                    courant = courant->suivant; // Saute le bloc vrai
                if (courant != NULL && courant->type == TYPE_SINON) courant = courant->suivant; // Va dans SINON
            } else {
                courant = courant->suivant; // Si VRAI, entre dans le bloc
            }
        }
        else {
            if (courant != NULL) courant = courant->suivant; // Sécurité : avance si rien ne correspond
        }
    }

    fprintf(f_exec, "\n--- EXECUTION TERMINEE AVEC SUCCES ---\n"); // Message final dans le fichier
    fclose(f_exec); // Ferme et enregistre le fichier
}

// =========================================================================
// NETTOYAGE : Libération de la mémoire vive (Obligatoire en C)
// =========================================================================

void liberer_memoire() {
    // 1. Libère la table des symboles (variables)
    Symbole *s_courant = table_symboles;
    while (s_courant != NULL) {
        Symbole *temp = s_courant;
        s_courant = s_courant->suivant;
        free(temp); // Libère chaque maillon un par un
    }
    // 2. Libère la liste des jetons
    TokenNode *t_courant = ma_liste_tokens;
    while (t_courant != NULL) {
        TokenNode *temp = t_courant;
        t_courant = t_courant->suivant;
        free(temp);
    }
}

// =========================================================================
// MAIN : Orchestration du compilateur
// =========================================================================

int main() {
    // On réinitialise le fichier d'erreur au début de chaque lancement
    FILE *fe = fopen("erreur.text", "w"); if(fe) fclose(fe);

    scanner();              // Étape 1 : Création de la liste de jetons
    analyse_syntaxique();   // Étape 2 : Vérification Grammaticale
    analyse_semantique();   // Étape 3 : Vérification Logique (variables)
    executeur();            // Étape 4 : Lancement de l'algorithme

    liberer_memoire();      // Étape 5 : Rendu de la mémoire au système
    printf("\n--- FIN DE PROGRAMME (Nettoyage RAM OK) ---\n");
    return 0;
}
