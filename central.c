#include <arpa/inet.h>
#include <errno.h>
#include <math.h>
#include <netinet/in.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <unistd.h>

#define PORT_CENTRAL 9002
#define BUFFER_SIZE 1024

double fpow(double base, long long exp) {
    double res = 1.0;
    while (exp > 0) {
        if (exp % 2 == 1) res = (res * base);
        base = (base * base);
        exp /= 2;
    }
    return res;
}

int es_operador(char c)
{
    return c=='+'||c=='-'||c=='*'||c=='/'||c=='^';
}

int prec(char op)
{
    switch(op)
    {
        case '+':
        case '-':
            return 1;
        case '*':
        case '/':
            return 2;
        case '^':
            return 3;
    }
    return 0;
}

char **tokenizar_infix(const char *s, int *ntok)
{
    char **arr = malloc(256 * sizeof(char*));
    int cap = 256;
    int n = 0;

    const char *p = s;

    while (*p)
    {
        if (*p == ' ')
        {
            p++;
            continue;
        }
        if ((*p >= '0' && *p <= '9') || *p == '.')
        {
            char buf[128]; int i = 0;
            while (*p && ((*p>='0'&&*p<='9')||*p=='.'))
            {
                if (i+1<128) buf[i++] = *p;
                p++;
            }
            buf[i] = '\0';
            if (n >= cap)
            {
                cap *= 2;
                arr = realloc(arr, cap * sizeof(char*));
            }
            arr[n++] = strdup(buf);
        }
        else if (es_operador(*p) || *p=='(' || *p==')')
        {
            char t[2] = {*p, '\0'};
            if (n >= cap)
            {
                cap *= 2;
                arr = realloc(arr, cap * sizeof(char*));
            }
            arr[n++] = strdup(t);
            p++;
        }
        else if (*p=='+'||*p=='-')
        {
            char t[2] = {*p, '\0'};
            if (n >= cap)
            {
                cap*=2;
                arr=realloc(arr,cap*sizeof(char*));
            }
            arr[n++]=strdup(t);
            p++;
        }
        else
        {
            // caracter invalido
            for (int i=0;i<n;i++) free(arr[i]);
            free(arr);
            *ntok=0;
            return NULL;
        }
    }
    *ntok = n; return arr;
}

char **infix_a_postfix(char **in, int nin, int *nout)
{
    char **out = malloc((nin+1)*sizeof(char*));
    char **stack = malloc((nin+1)*sizeof(char*));
    int sp = 0, op = 0;

    for (int i=0;i<nin;i++)
    {
        char *t = in[i];
        if ((t[0]>='0' && t[0]<='9') || (t[0]=='.' && t[1]))
        {
            out[op++] = strdup(t);
        }
        else if (es_operador(t[0]) && t[1]=='\0')
        {
            while (sp>0 && es_operador(stack[sp-1][0]) && ((prec(stack[sp-1][0]) > prec(t[0])) || (prec(stack[sp-1][0])==prec(t[0]) && t[0] != '^')))
            {
                out[op++] = strdup(stack[--sp]);
            }
            stack[sp++] = t;
        }
        else if (t[0]=='(')
        {
            stack[sp++] = t;
        }
        else if (t[0]==')')
        {
            while (sp>0 && stack[sp-1][0] != '(')
            {
                out[op++] = strdup(stack[--sp]);
            }
            if (sp==0)
            {
                for (int j=0;j<op;j++)free(out[j]);
                free(out);
                free(stack);
                return NULL;
            }
            sp--; // pop '('
        }
        else
        {
            // desconocido
            for (int j=0;j<op;j++) free(out[j]);
            free(out);
            free(stack);
            return NULL;
        }
    }
    while (sp>0)
    {
        if (stack[sp-1][0]=='(' || stack[sp-1][0]==')')
        {
            for (int j=0;j<op;j++) free(out[j]);
            free(out);
            free(stack);
            return NULL;
        }
        out[op++] = strdup(stack[--sp]);
    }
    free(stack);
    *nout = op;
    return out;
}

int eval_postfix(char **tokens, int nt, double *out)
{
    double *st = malloc(nt * sizeof(double));
    int sp = 0;
    for (int i=0;i<nt;i++)
    {
        char *t = tokens[i];
        char *endptr;
        double v = strtod(t, &endptr);
        if (endptr != t && *endptr == '\0')
        {
            st[sp++] = v;
        }
        else if (strlen(t)==1 && es_operador(t[0]))
        {
            if (sp < 2) { free(st); return 0; }
            double b = st[--sp];
            double a = st[--sp];
            double r = 0.0;
            switch(t[0])
            {
                case '+': r = a + b; break;
                case '-': r = a - b; break;
                case '*': r = a * b; break;
                case '/': if (b == 0.0) { free(st); return 0; } r = a / b; break;
                case '^': r = fpow(a,b); break;
            }
            st[sp++] = r;
        }
        else
        {
            free(st);
            return 0;
        }
    }
    if (sp != 1)
    {
        free(st);
        return 0;
    }
    *out = st[0];
    free(st);
    return 1;
}

int evaluar_mensaje(const char *mensaje, char *ans, size_t size)
{
    if (!mensaje || !ans) return -1;
    while (*mensaje == ' ') mensaje++;

    char tipo = *mensaje;
    if (tipo==0) return snprintf(ans, size, "ERR MALFORMED\n");

    const char *expr = mensaje + 1;
    while (*expr == ' ') expr++;

    if (tipo == 'I')
    {
        int ntok = 0;
        char **toks = tokenizar_infix(expr, &ntok);
        if (!toks) return snprintf(ans, size, "ERR TOKENIZE\n");
        int nout = 0;
        char **post = infix_a_postfix(toks, ntok, &nout);
        for (int i=0;i<ntok;i++) free(toks[i]);
        free(toks);
        if (!post) return snprintf(ans, size, "ERR SYNTAX\n");
        double val;
        int ok = eval_postfix(post, nout, &val);
        for (int i=0;i<nout;i++) free(post[i]);
        free(post);
        if (!ok) return snprintf(ans, size, "ERR EVAL\n");
        return snprintf(ans, size, "%.12g\n", val);
    }
    else if (tipo == 'S')
    {
        char *copy = strdup(expr);
        if (!copy) return snprintf(ans, size, "ERR MEM\n");
        char *tokens[BUFFER_SIZE];
        int nt = 0;
        char *tk = strtok(copy, " ");
        while (tk && nt < BUFFER_SIZE) tokens[nt++] = tk, tk = strtok(NULL, " ");
        double val;
        int ok = eval_postfix(tokens, nt, &val);
        free(copy);
        if (!ok) return snprintf(ans, size, "ERR EVAL\n");
        return snprintf(ans, size, "%.12g\n", val);
    }
    else if (tipo == 'P')
    {
        // prefix: convertir a postfix revertiendo tokens
        char *copy = strdup(expr);
        if (!copy) return snprintf(ans, size, "ERR MEM\n");
        char *tokens[BUFFER_SIZE];
        int nt = 0;
        char *tk = strtok(copy, " ");
        while (tk && nt < BUFFER_SIZE) tokens[nt++] = tk, tk = strtok(NULL, " ");

        char *stack[BUFFER_SIZE]; int sp = 0;
        for (int i = nt - 1; i >= 0; --i)
        {
            char *t = tokens[i];
            char *endptr;
            strtod(t, &endptr);

            if (endptr != t && *endptr == '\0')
            {
                stack[sp++] = strdup(t);
            }
            else if (strlen(t) == 1 && es_operador(t[0]))
            {
                if (sp < 2)
                {
                    for (int j=0;j<sp;j++) free(stack[j]);
                    free(copy);
                    return snprintf(ans, size, "ERR SYNTAX\n");
                }
                char *a = stack[--sp];
                char *b = stack[--sp];
                /* Tamaño seguro para "a b t" + null */
                size_t L = strlen(a) + strlen(b) + strlen(t) + 3;
                char *comb = malloc(L);
                if (!comb)
                {
                    /* liberación segura */
                    free(a); free(b);
                    for (int j=0;j<sp;j++) free(stack[j]);
                    free(copy);
                    return snprintf(ans, size, "ERR MEM\n");
                }
                snprintf(comb, L, "%s %s %s", a, b, t);
                free(a);
                free(b);
                stack[sp++] = comb;
            }
            else
            {
                for (int j=0;j<sp;j++) free(stack[j]);
                free(copy);
                return snprintf(ans,size,"ERR SYNTAX\n");
            }
        }
        if (sp != 1)
        {
            for (int j=0;j<sp;j++) free(stack[j]);
            free(copy);
            return snprintf(ans,size,"ERR SYNTAX\n");
        }
        // ahora stack[0] contiene un string postfix
        char *poststr = stack[0];

        char *tokens2[BUFFER_SIZE];
        int nt2 = 0;
        char *c2 = strdup(poststr);
        char *tk2 = strtok(c2, " ");
        while (tk2 && nt2 < BUFFER_SIZE) tokens2[nt2++] = tk2, tk2 = strtok(NULL, " ");

        double val; int ok = eval_postfix(tokens2, nt2, &val);
        free(c2);
        free(poststr);
        free(copy);
        if (!ok) return snprintf(ans, size, "ERR EVAL\n");
        return snprintf(ans, size, "%.12g\n", val);
    }
    else
    {
        return snprintf(ans, size, "ERR TYPE\n");
    }
}

int main() {
    int listen_fd, intermedio_fd;
    struct sockaddr_in serv_addr, intermedio_addr;
    socklen_t intermedio_len = sizeof(intermedio_addr);
    char buffer[BUFFER_SIZE] = {0};

    // Crear socket de escucha
    if ((listen_fd = socket(AF_INET, SOCK_STREAM, 0)) == 0)
    {
        perror("socket falló");
        exit(EXIT_FAILURE);
    }

    serv_addr.sin_family = AF_INET;
    serv_addr.sin_addr.s_addr = INADDR_ANY; // Escuchar en todas las interfaces
    serv_addr.sin_port = htons(PORT_CENTRAL);

    // Bind: Asignar el puerto al socket
    if (bind(listen_fd, (struct sockaddr *)&serv_addr, sizeof(serv_addr)) < 0)
    {
        perror("bind falló");
        close(listen_fd);
        exit(EXIT_FAILURE);
    }

    // Listen: Poner el socket en modo de escucha
    if (listen(listen_fd, 3) < 0)
    {
        perror("listen falló");
        close(listen_fd);
        exit(EXIT_FAILURE);
    }

    printf("Servidor Central escuchando en el puerto %d...\n", PORT_CENTRAL);

    // 4. Bucle principal para aceptar conexiones
    while (1)
    {
        // Accept: Aceptar una conexión (del servidor intermedio)
        if ((intermedio_fd = accept(listen_fd, (struct sockaddr *)&intermedio_addr, &intermedio_len)) < 0)
        {
            perror("accept falló");
            continue; // Seguir intentando
        }

        printf("Conexion aceptada del Servidor Intermedio.\n");

        // Recv: Recibir la expresión
        int valread = recv(intermedio_fd, buffer, BUFFER_SIZE - 1, 0);
        if (valread > 0)
        {
            buffer[valread] = '\0'; // Asegurar fin de string
            printf("Servidor Central recibió: %s\n", buffer);

            char resultado[BUFFER_SIZE];
            evaluar_mensaje(buffer, resultado, sizeof(resultado));
            printf("Servidor Central enviando resultado: %s\n", resultado);

            // Send: Enviar el resultado de vuelta al intermedio
            send(intermedio_fd, resultado, strlen(resultado), 0);
        }

        // Close: Cerrar la conexión con este intermedio
        close(intermedio_fd);
        printf("Conexión con Intermedio cerrada. Esperando nuevo cliente...\n\n");
    }

    close(listen_fd); // Cerrar socket de escucha (nunca se alcanza en este bucle)
    return 0;
}