#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <fcntl.h>
#include <string.h>
#include <errno.h>
#include <signal.h>
#include <time.h>

static char fifo_path[256];
static pid_t *children = NULL;
static int children_n = 0;
static int fifo_fd = -1;

static void cleanup(void)
{
    if (fifo_fd >= 0)
        close(fifo_fd);
    if (fifo_path[0] != '\0')
        unlink(fifo_path);
    if (children)
        free(children);
}

static void on_signal(int sig)
{
    (void)sig;
    if (children)
    {
        for (int i = 0; i < children_n; i++)
        {
            if (children[i] > 0)
                kill(children[i], SIGTERM);
        }
    }
    _exit(130);
}

int main(int argc, char **argv)
// liczba argumentow liczba napisow
{
    if (argc != 2)
    {
        fprintf(stderr, "Uzycie: %s N\n", argv[0]);
        return 1;
    }

    char *end = NULL;
    long n_long = strtol(argv[1], &end, 10);
    if (!end || *end != '\0' || n_long <= 0 || n_long > 100000)
    {
        fprintf(stderr, "Niepoprawne N\n");
        return 1;
    }
    int N = (int)n_long;

    children = (pid_t *)calloc((size_t)N, sizeof(pid_t));
    // alokacja tablicy children na PIDy alokacja wyzerowanie pamieci i rozmiar PID
    if (!children)
    {
        perror("calloc");
        return 2;
    }
    children_n = N;

    snprintf(fifo_path, sizeof(fifo_path), "/tmp/kolektor_fifo_%ld", (long)getpid());

    atexit(cleanup);

    struct sigaction sa;
    memset(&sa, 0, sizeof(sa));
    sa.sa_handler = on_signal;
    sigemptyset(&sa.sa_mask);
    sigaction(SIGINT, &sa, NULL);
    sigaction(SIGTERM, &sa, NULL);

    if (mkfifo(fifo_path, 0600) < 0)
    {
        perror("mkfifo");
        return 3;
    }

    fifo_fd = open(fifo_path, O_RDWR);
    // otwarcie do czytania i zapisu
    if (fifo_fd < 0)
    {
        perror("open fifo");
        return 4;
    }

    FILE *fifo_in = fdopen(dup(fifo_fd), "r");
    if (!fifo_in)
    {
        perror("fdopen");
        return 5;
    }
    // umożliwiam czytanie z potoku

    for (int i = 0; i < N; i++)
    {
        pid_t pid = fork();
        // tworzenie nowego procesu
        if (pid < 0)
        {
            perror("fork");
            return 6;
        }

        if (pid == 0)
        {
            int wfd = open(fifo_path, O_WRONLY);
            // dzieck otwiera fifo do zapisu
            if (wfd < 0)
                _exit(10);

            unsigned seed = (unsigned)(time(NULL) ^ (unsigned)getpid() ^ (unsigned)(getppid() << 16));
            // ustawienei ziarna losowosci
            srand(seed);
            // ustawia generator
            int val = rand() % 1000;

            dprintf(wfd, "%ld %d\n", (long)getpid(), val);
            // wysylanie danych dziecka do fifo
            close(wfd);
            _exit(0);
        }

        children[i] = pid;
    }
    // rodzic tworzy N dzieci, a każde dziecko wysyła do FIFO swój PID i losową liczbę

    long long sum = 0;
    int received = 0;

    while (received < N)
    {
        char line[128];
        if (!fgets(line, sizeof(line), fifo_in))
        {
            if (ferror(fifo_in) && errno == EINTR)
            {
                clearerr(fifo_in);
                continue;
            }
            break;
        }

        long pid_val = 0;
        int num = 0;
        if (sscanf(line, "%ld %d", &pid_val, &num) == 2)
        {
            sum += num;
            received++;
        }
    }
    // odczytanie kolejnych linii z potoku FIFO, aż rodzic odbierze komunikaty od wszystkich N procesów potomnych

    fclose(fifo_in);

    for (int i = 0; i < N; i++)
    {
        if (children[i] > 0)
            waitpid(children[i], NULL, 0);
    }
    // czekanie na zamkniecie procesow potomnych

    if (received != N)
    {
        fprintf(stderr, "Odebrano %d/%d komunikatow\n", received, N);
        return 7;
    }

    printf("%lld\n", sum);
    return 0;
}

// gcc task4.c -o task4
