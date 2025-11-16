#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <ctype.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>

#define PORT_INTERMEDIO 9001 // Puerto donde escucha este servidor
#define PORT_CENTRAL 9002    // Puerto del servidor central
#define IP_CENTRAL "127.0.0.1" // IP del servidor central
#define BUFFER_SIZE 1024

// Función para conectarse al servidor central
int conectar_al_central(const char* expresion, char* respuesta)
{
    int central_fd;
    struct sockaddr_in central_addr;

    if ((central_fd = socket(AF_INET, SOCK_STREAM, 0)) < 0)
    {
        perror("Socket (central) creation error");
        return -1;
    }

    central_addr.sin_family = AF_INET;
    central_addr.sin_port = htons(PORT_CENTRAL);

    if (inet_pton(AF_INET, IP_CENTRAL, &central_addr.sin_addr) <= 0)
    {
        perror("Invalid address (central)");
        close(central_fd);
        return -1;
    }

    // Conectar al servidor central
    if (connect(central_fd, (struct sockaddr *)&central_addr, sizeof(central_addr)) < 0)
    {
        perror("Connection (central) Failed");
        close(central_fd);
        return -1;
    }

    // Enviar la expresión al central
    send(central_fd, expresion, strlen(expresion), 0);
    printf("Intermedio: Expresión enviada al Servidor Central.\n");

    // Recibir la respuesta del central
    int valread = recv(central_fd, respuesta, BUFFER_SIZE - 1, 0);
    if (valread > 0)
    {
        respuesta[valread] = '\0';
    }
    else
    {
        strcpy(respuesta, "Error: No hubo respuesta del S. Central");
    }

    close(central_fd);
    return 0;
}

int es_operador(char c)
{
    return c=='+' || c=='-' || c=='*' || c=='/' || c=='^';
}

//validar infija
int vinfija(char *s) {
    int depth = 0; //Para llevar cuenta de paréntesis
    int uop = 1; //Si el último fue operador (empieza en 1 (True en C) para permitir unarios al principio)
    char *p = s;
    int udig = 0; //Si el último fue digito

    while (*p) {
        char c = *p;
        if (c == ' ')
        {
            p++;
            continue;
        }
        if (c == '(')
        {
            depth++;
            uop = 1;
        }
        else if (c == ')')
        {
            if (depth <= 0) return 0;
            depth--;
            uop = 0;
        }
        else if ((c >= '0' && c <= '9') || c == '.')
        {
            udig = 1;
            uop = 0;
        }
        else if (es_operador(c))
        {
            if (uop)
            {
                // podría ser unario + o -; aceptar unario + o - cuando uop es cero (al principio)
                if (!(c=='+'||c=='-')) return 0;
            }
            else
            {
                uop = 1;
            }
        }
        else
        {
            return 0; // caracter ivalido
        }
        p++;
    }
    if (depth != 0) return 0;
    if (!udig) return 0;
    return 1;
}

// validar postfija operadores y operandos separados por espacios
int vpostfija(char *s)
{
    int stack = 0;
    char tok[BUFFER_SIZE];
    const char *p = s;

    while (*p)
    {
        while (*p == ' ') p++;
        if (!*p) break;

        int i = 0;
        if (( *p >= '0' && *p <= '9') || *p=='.' || ((*p=='-'||*p=='+') && (*(p+1)>='0' && *(p+1)<='9')))
        {
            // operando (puede ser positivo o negativo)
            if (*p=='+'||*p=='-') // Para registrar operador unario
            {
                tok[i++] = *p++;
            }
            while (*p && ( (*p>='0'&&*p<='9') || *p=='.')) tok[i++] = *p++;
        }
        else
        {
            //es un operador
            tok[i++] = *p++;
        }
        tok[i] = '\0';

        // decidir si el token es un numero
        char *endptr;
        double val = strtod(tok, &endptr);
        if (endptr != tok && *endptr == '\0')
        {
            stack++; //fue un número
        }
        else if (strlen(tok) == 1 && es_operador(tok[0]))
        {
            if (stack < 2) return 0;
            stack--; //fue un operador
        }
        else
        {
            return 0;
        }
    }

    return stack == 1; //al final debe quedar un operador porque como son operaciones binarias deberá de haber un número más que el número de operadores
}

// validar prefija, similar a postfija pero escanea en orden inverso
int vprefija(char *s)
{
    char *copy = strdup(s);
    if (!copy) return 0;
    char *tokens[BUFFER_SIZE];
    int nt = 0;
    char *tok = strtok(copy, " ");

    while (tok && nt < BUFFER_SIZE)
    {
        tokens[nt++] = tok;
        tok = strtok(NULL, " ");
    }

    if (nt == 0)
    {
        free(copy);
        return 0;
    }

    int stack = 0;
    for (int i = nt - 1; i >= 0; --i)
    {
        char *t = tokens[i];
        char *endptr;
        strtod(t, &endptr);

        if (endptr != t && *endptr == '\0')
        {
            stack++;
        }
        else if (strlen(t) == 1 && es_operador(t[0]))
        {
            if (stack < 2) {
                free(copy);
                return 0;
            }
            stack--;
        }
        else
        {
            free(copy);
            return 0;
        }
    }
    free(copy);
    return stack == 1; //misma razón que en validar postfija
}

int main()
{
    int listen_fd, cliente_fd;
    struct sockaddr_in serv_addr, cliente_addr;
    socklen_t cliente_len = sizeof(cliente_addr);
    char buffer[BUFFER_SIZE] = {0};

    // Crear socket de escucha (para el cliente)
    if ((listen_fd = socket(AF_INET, SOCK_STREAM, 0)) == 0)
    {
        perror("fallo al crear socket");
        exit(EXIT_FAILURE);
    }

    serv_addr.sin_family = AF_INET;
    serv_addr.sin_addr.s_addr = INADDR_ANY;
    serv_addr.sin_port = htons(PORT_INTERMEDIO);

    // Bind
    if (bind(listen_fd, (struct sockaddr *)&serv_addr, sizeof(serv_addr)) < 0)
    {
        perror("fallo en bind");
        close(listen_fd);
        exit(EXIT_FAILURE);
    }

    // Listen
    if (listen(listen_fd, 3) < 0)
    {
        perror("fallo en listen");
        close(listen_fd);
        exit(EXIT_FAILURE);
    }

    printf("Servidor Intermedio escuchando en el puerto %d...\n", PORT_INTERMEDIO);

    // Bucle principal para aceptar clientes
    while (1)
    {
        if ((cliente_fd = accept(listen_fd, (struct sockaddr *)&cliente_addr, &cliente_len)) < 0)
        {
            perror("accept failed");
            continue;
        }

        printf("Conexion aceptada de un Cliente.\n");

        // Recv: Recibir la expresión del cliente
        int valread = recv(cliente_fd, buffer, BUFFER_SIZE - 1, 0);
        if (valread > 0)
        {
            buffer[valread] = '\0';
            printf("Intermedio: Recibido del Cliente: %s\n", buffer);

            char tipo = buffer[0];
            int offset = 1;
            while (buffer[offset] == ' ') offset++;

            int es_valida;
            if (tolower(tipo) == 'i') es_valida = vinfija(buffer+offset);
            else if (tolower(tipo) == 'p') es_valida = vprefija(buffer+offset);
            else if (tolower(tipo) == 's') es_valida = vpostfija(buffer+offset);

            if (es_valida)
            {
                // Es válida: Despachar al Servidor Central
                printf("Intermedio: Expresión válida. Contactando al S. Central...\n");
                char respuesta_central[BUFFER_SIZE] = {0};
                
                if (conectar_al_central(buffer, respuesta_central) == 0)
                {
                    // Enviar resultado del Central de vuelta al Cliente
                    printf("Intermedio: Enviando resultado '%s' al Cliente.\n", respuesta_central);
                    send(cliente_fd, respuesta_central, strlen(respuesta_central), 0);
                }
                else
                {
                    // Error al contactar al central
                    char *error_msg = "Error: Falla de comunicacion con el Servidor Central";
                    send(cliente_fd, error_msg, strlen(error_msg), 0);
                }

            }
            else
            {
                // No es válida: Enviar error al Cliente
                printf("Intermedio: Expresión invalida. Enviando error al Cliente.\n");
                char *error_msg = "Error: La expresion aritmetica es incorrecta segun su tipo.";
                send(cliente_fd, error_msg, strlen(error_msg), 0);
            }
        }

        //Close: Cerrar la conexión con este cliente
        close(cliente_fd);
        printf("Conexión con Cliente cerrada. Esperando nuevo cliente...\n\n");
    }

    close(listen_fd);
    return 0;
}