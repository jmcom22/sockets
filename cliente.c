#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>

#define PORT_INTERMEDIO 9001
#define IP_INTERMEDIO "127.0.0.1"
#define BUFFER_SIZE 1024

int main()
{
    int sock_fd;
    struct sockaddr_in serv_addr;
    char buffer[BUFFER_SIZE] = {0};
    char expresion[BUFFER_SIZE] = {0};

    // Crear socket
    if ((sock_fd = socket(AF_INET, SOCK_STREAM, 0)) < 0)
    {
        perror("Error en creacion de socket");
        return -1;
    }

    serv_addr.sin_family = AF_INET;
    serv_addr.sin_port = htons(PORT_INTERMEDIO);

    // Convertir dirección IP
    if (inet_pton(AF_INET, IP_INTERMEDIO, &serv_addr.sin_addr) <= 0)
    {
        perror("Direccion no soportada o invalida");
        close(sock_fd);
        return -1;
    }

    // Connect: Conectar al servidor intermedio
    if (connect(sock_fd, (struct sockaddr *)&serv_addr, sizeof(serv_addr)) < 0)
    {
        perror("Coneccion fallida");
        close(sock_fd);
        return -1;
    }

    printf("Conectado al Servidor Intermedio.\n");
    printf("Introducir la expresion: ");
    
    // Leer la expresión del usuario
    fgets(expresion, BUFFER_SIZE - 1, stdin);
    expresion[strcspn(expresion, "\n")] = 0;

    // Send: Enviar la expresión al intermedio
    send(sock_fd, expresion, strlen(expresion), 0);
    printf("Expresión enviada: %s\n", expresion);

    // Recv: Recibir la respuesta (resultado o error)
    int valread = recv(sock_fd, buffer, BUFFER_SIZE - 1, 0);
    if (valread > 0)
    {
        buffer[valread] = '\0';
        printf("Respuesta del Servidor: %s\n", buffer);
    }
    else
    {
        printf("No se recibió respuesta o la conexión se cerró.\n");
    }

    // Close: Cerrar la conexión
    close(sock_fd);
    return 0;
}