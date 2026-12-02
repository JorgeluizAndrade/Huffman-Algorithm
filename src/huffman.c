#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdbool.h>
#include <time.h>


// link referencia ->  https://gist.github.com/soaresfabricio/721a19d1c2d390c6e147

typedef unsigned char byte;

typedef struct nodeTree
{
    int frequency;
    byte character;

    struct nodeTree *left;
    struct nodeTree *right;
} NodeTree;

typedef struct nodeList
{
    NodeTree *treeNode;
    struct nodeList *next;
} NodeList;

typedef struct list
{
    NodeList *head;
    int elements;
} List;

/* =========================
   Node Creation
   ========================= */

NodeList *newNodeList(NodeTree *treeNode)
{
    NodeList *newNode = malloc(sizeof(*newNode));

    if (!newNode)
        return NULL;

    newNode->treeNode = treeNode;
    newNode->next = NULL;

    return newNode;
}

NodeTree *newNodeTree(byte character, int frequency,
                      NodeTree *left, NodeTree *right)
{
    NodeTree *newNode = malloc(sizeof(*newNode));

    if (!newNode)
        return NULL;

    newNode->character = character;
    newNode->frequency = frequency;
    newNode->left = left;
    newNode->right = right;

    return newNode;
}

/* =========================
   Priority List
   ========================= */

void insertList(NodeList *newNode, List *list)
{
    if (!newNode || !list)
        return;

    if (!list->head || newNode->treeNode->frequency < list->head->treeNode->frequency)
    {
        newNode->next = list->head;
        list->head = newNode;
    }
    else
    {
        NodeList *current = list->head;

        while (current->next &&
               current->next->treeNode->frequency <= newNode->treeNode->frequency)
        {
            current = current->next;
        }

        newNode->next = current->next;
        current->next = newNode;
    }

    list->elements++;
}

NodeTree *popMinList(List *list)
{
    if (!list || !list->head)
        return NULL;

    NodeList *aux = list->head;
    NodeTree *treeNode = aux->treeNode;

    list->head = aux->next;

    free(aux);

    list->elements--;

    return treeNode;
}

/* =========================
   Frequency Calculation
   ========================= */

void getByteFrequency(FILE *input, unsigned int *byteFrequencies)
{
    byte character;

    while (fread(&character, 1, 1, input) == 1)
    {
        byteFrequencies[character]++;
    }

    rewind(input);
}

/* =========================
   Huffman Code
   ========================= */

bool getCode(NodeTree *node, byte character, char *buffer, int size)
{
    if (!node)
        return false;

    if (!node->left && !node->right && node->character == character)
    {
        buffer[size] = '\0';
        return true;
    }

    bool found = false;

    if (node->left)
    {
        buffer[size] = '0';

        found = getCode(node->left, character, buffer, size + 1);
    }

    if (!found && node->right)
    {
        buffer[size] = '1';

        found = getCode(node->right, character, buffer, size + 1);
    }

    if (!found)
        buffer[size] = '\0';

    return found;
}

/* =========================
   Huffman Tree
   ========================= */

NodeTree *buildHuffmanTree(unsigned int *byteFrequencies)
{
    List list = {NULL, 0};

    for (int i = 0; i < 256; i++)
    {
        if (byteFrequencies[i])
        {
            NodeTree *treeNode = newNodeTree(i, byteFrequencies[i], NULL, NULL);

            if (!treeNode)
                return NULL;

            NodeList *listNode = newNodeList(treeNode);

            if (!listNode)
            {
                free(treeNode);
                return NULL;
            }

            insertList(listNode, &list);
        }
    }

    while (list.elements > 1)
    {
        NodeTree *left = popMinList(&list);
        NodeTree *right = popMinList(&list);

        NodeTree *parent = newNodeTree(
            '#',
            left->frequency + right->frequency,
            left,
            right
        );

        if (!parent)
        {
            // Em caso de falha, libera as árvores restantes.
            // A árvore já removida também precisa ser liberada.
            // O tratamento completo de falhas pode ser expandido.
            return NULL;
        }

        NodeList *listNode = newNodeList(parent);

        if (!listNode)
        {
            free(parent);
            return NULL;
        }

        insertList(listNode, &list);
    }

    return popMinList(&list);
}

/* =========================
   Memory Management
   ========================= */

void freeHuffmanTree(NodeTree *node)
{
    if (!node)
        return;

    freeHuffmanTree(node->left);
    freeHuffmanTree(node->right);

    free(node);
}

/* =========================
   Bit Manipulation
   ========================= */

int getBit(FILE *input, int position, byte *aux)
{
    if (position % 8 == 0)
    {
        if (fread(aux, 1, 1, input) != 1)
            return -1;
    }

    return !!((*aux) & (1 << (position % 8)));
}

/* =========================
   Error Handling
   ========================= */

void fileError(void)
{
    fprintf(stderr, "Error: Unable to open file.\n");
    exit(EXIT_FAILURE);
}

/* =========================
   Compression
   ========================= */

void compressFile(const char *inputFile, const char *outputFile)
{
    clock_t start = clock();

    unsigned int byteFrequencies[256] = {0};

    FILE *input = fopen(inputFile, "rb");

    if (!input)
        fileError();

    FILE *output = fopen(outputFile, "wb");

    if (!output)
    {
        fclose(input);
        fileError();
    }

    getByteFrequency(input, byteFrequencies);

    NodeTree *root = buildHuffmanTree(byteFrequencies);

    if (!root)
    {
        fclose(input);
        fclose(output);
        return;
    }

    // Grava a tabela de frequências no início do arquivo.
    fwrite(byteFrequencies, sizeof(unsigned int), 256, output);

    // Reserva espaço para armazenar a quantidade de bits.
    fseek(output, sizeof(unsigned int), SEEK_CUR);

    byte character;
    unsigned int size = 0;
    byte aux = 0;

    while (fread(&character, 1, 1, input) == 1)
    {
        char buffer[1024] = {0};

        getCode(root, character, buffer, 0);

        for (char *i = buffer; *i; i++)
        {
            if (*i == '1')
                aux |= (1 << (size % 8));

            size++;

            if (size % 8 == 0)
            {
                fwrite(&aux, 1, 1, output);
                aux = 0;
            }
        }
    }

    // Escreve os bits restantes.
    if (size % 8 != 0)
        fwrite(&aux, 1, 1, output);

    // Volta à posição reservada para gravar o tamanho.
    fseek(output, 256 * sizeof(unsigned int), SEEK_SET);
    fwrite(&size, sizeof(unsigned int), 1, output);

    clock_t end = clock();
    double elapsedTime = (double)(end - start) / CLOCKS_PER_SEC;

    fseek(input, 0L, SEEK_END);
    double inputSize = ftell(input);

    fseek(output, 0L, SEEK_END);
    double outputSize = ftell(output);

    freeHuffmanTree(root);

    printf(
        "Input file: %s (%.2f KB)\n"
        "Output file: %s (%.2f KB)\n"
        "Elapsed time: %.4f s\n",
        inputFile, inputSize / 1000,
        outputFile, outputSize / 1000,
        elapsedTime
    );

    if (inputSize > 0)
    {
        printf(
            "Compression rate: %.2f%%\n",
            (100.0 * outputSize) / inputSize
        );
    }

    fclose(input);
    fclose(output);
}

/* =========================
   Decompression
   ========================= */

void decompressFile(const char *inputFile, const char *outputFile)
{
    clock_t start = clock();

    unsigned int byteFrequencies[256] = {0};

    FILE *input = fopen(inputFile, "rb");

    if (!input)
        fileError();

    FILE *output = fopen(outputFile, "wb");

    if (!output)
    {
        fclose(input);
        fileError();
    }

    // Lê a tabela de frequências.
    fread(byteFrequencies, sizeof(unsigned int), 256, input);

    // Reconstrói a árvore de Huffman.
    NodeTree *root = buildHuffmanTree(byteFrequencies);

    if (!root)
    {
        fclose(input);
        fclose(output);
        return;
    }

    // Lê a quantidade de bits codificados.
    unsigned int size;
    fread(&size, sizeof(unsigned int), 1, input);

    unsigned int position = 0;
    byte aux = 0;

    while (position < size)
    {
        NodeTree *current = root;

        while (current->left || current->right)
        {
            int bit = getBit(input, position++, &aux);

            if (bit < 0)
                break;

            current = bit ? current->right : current->left;
        }

        if (current->left || current->right)
            break;

        fwrite(&current->character, 1, 1, output);
    }

    freeHuffmanTree(root);

    clock_t end = clock();
    double elapsedTime = (double)(end - start) / CLOCKS_PER_SEC;

    fseek(input, 0L, SEEK_END);
    double inputSize = ftell(input);

    fseek(output, 0L, SEEK_END);
    double outputSize = ftell(output);

    printf(
        "Input file: %s (%.2f KB)\n"
        "Output file: %s (%.2f KB)\n"
        "Elapsed time: %.4f s\n",
        inputFile, inputSize / 1000,
        outputFile, outputSize / 1000,
        elapsedTime
    );

    if (inputSize > 0)
    {
        printf(
            "Decompression rate: %.2f%%\n",
            (100.0 * outputSize) / inputSize
        );
    }

    fclose(input);
    fclose(output);
}

/* =========================
   Main
   ========================= */

int main(int argc, char *argv[])
{
    // Caso os parâmetros informados sejam insuficientes
    if (argc < 4)
    {
        printf("Uso: huffman [OPCAO] [ARQUIVO] [ARQUIVO]\n\n");
        printf("Opcoes:\n");
        printf("\t-c\tComprime\n");
        printf("\t-x\tDescomprime\n");
        printf("\nExemplo: ./huffman -c comprima.isso nisso.hx\n");
        return 0;
    }

    if (strcmp("-c", argv[1]) == 0)
    {
        if (strstr(argv[3], ".hx"))
        {
            compressFile(argv[2], argv[3]);
        }
        else
        {
            printf("O arquivo resultante da compressao deve ter a extensao '.hx'.\n");
            printf("Exemplo: \n\t./huffman -c comprima.isso nisso.hx\n");
            return 0;
        }
    }
    else if (strcmp("-x", argv[1]) == 0)
    {
        if (strstr(argv[2], ".hx"))
        {
            decompressFile(argv[2], argv[3]);
        }
        else
        {
            printf("O arquivo a ser descomprimido deve ter a extensao '.hx'.\n");
            printf("Exemplo: \n\t./huffman -x descomprime.hx nisso.extensao\n");
            return 0;
        }
    }
    else
    {
        printf("Uso: huffman [OPCAO] [ARQUIVO] [ARQUIVO]\n\n");
        printf("Opcoes:\n");
        printf("\t-c\tComprime\n");
        printf("\t-x\tDescomprime\n");
        printf("\nExemplo: ./huffman -c comprima.isso nisso.hx\n");
        return 0;
    }

    //CompressFile("meslo.ttf", "meslo.hx");
    //DecompressFile("meslo.hx", "meslo_copy.ttf");

    return 0;
}