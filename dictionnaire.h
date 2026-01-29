#ifndef DICTIONNAIRE_H
#define DICTIONNAIRE_H

// Types de Jetons (Tokens)
typedef enum {
    TYPE_ENTIER_KEY, TYPE_CHAINE_KEY, // mots-clés : entier, chaine
    TYPE_IDENTIFIANT,                 // nom de variable (ex: x)
    TYPE_ENTIER_LITERAL,              // nombre (ex: 10)
    TYPE_CHAINE_LITERAL,              // texte (ex: "hello")
    TYPE_EGAL, TYPE_POINT_VIRGULE,    // = ;
    TYPE_PAREN_OUV, TYPE_PAREN_FER,   // ( )
    TYPE_PLUS, TYPE_MOINS, TYPE_MULT, TYPE_DIV, // + - * /
    TYPE_ECRIRE, TYPE_LIRE,           // fonctions E/S
    TYPE_SI, TYPE_ALORS, TYPE_SINON, TYPE_FINSI, // conditions
    TYPE_FIN_FICHIER,TYPE_SUPERIEUR,TYPE_INFERIEUR,TYPE_EGALEGAL
} TokenType;

// Mots-clés en français
#define KW_ENTIER "entier"
#define KW_CHAINE "chaine"
#define KW_ECRIRE "ecrire"
#define KW_LIRE   "lire"
#define KW_SI     "si"
#define KW_ALORS  "alors"
#define KW_SINON  "sinon"
#define KW_FINSI  "finsi"

#endif
