#define _POSIX_C_SOURCE 200809L

#include <errno.h>
#include <pthread.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

#include "discography.h"

#define ERR(source) (perror(source), fprintf(stderr, "%s:%d\n", __FILE__, __LINE__), exit(EXIT_FAILURE))

/* Funkcje pomocnicze. Rozwiazanie etapow 1-4 napisz samodzielnie. */
void usage(char* pname)
{
    fprintf(stderr, "USAGE: %s a s n\n", pname);
    fprintf(stderr, "1 <= a <= %d; s > 0; n > 0\n", MAX_ALBUMS);
    exit(EXIT_FAILURE);
}

void ms_sleep(unsigned int milli)
{
    struct timespec ts;
    ts.tv_sec = milli / 1000;
    ts.tv_nsec = (long)(milli % 1000) * 1000000L;
    while (nanosleep(&ts, &ts) == -1)
    {
        if (errno != EINTR)
            ERR("nanosleep");
    }
}

typedef struct
{
    discography_t* discography;
    pthread_mutex_t* mutexes;
    sigset_t mask;
    pthread_mutex_t stop_mutex;
    int stop;
    pthread_mutex_t taylor_mutex;
} concert_t;

typedef struct
{
    concert_t* concert;
    int stage_id;
    pthread_t tid;
    unsigned int seed;
    int n;
} stage_t;

// void* worker(void* arg)
// {
//     concert_t* concert = (concert_t*)arg;
//     int index = rand_r(&concert->seed) % concert->discography->song_count;
//     song_t* song = &concert->discography->songs[index];
//     int time_of_playing = rand_r(&concert->seed) % (MAX_DURATION - MIN_DURATION + 1) + MIN_DURATION;
//
//     printf("Singing '%s' from '%s'\n", song->title, song->album);
//     ms_sleep(time_of_playing);
//     printf("Finished '%s' from '%s'\n", song->title, song->album);
//     return NULL;
// }

void* signal_worker(void* arg)
{
    concert_t* concert = (concert_t*)arg;
    int sig;
    while (1)
    {
        if (sigwait(&concert->mask, &sig) != 0)
        {
            fprintf(stderr, "sigwait error\n");
            exit(EXIT_FAILURE);
        }
        switch (sig)
        {
            case SIGINT:
                pthread_mutex_lock(&concert->stop_mutex);
                concert->stop = 1;
                pthread_mutex_unlock(&concert->stop_mutex);
                break;
            default:
                break;
        }
    }
    return NULL;
}

void* stage_worker(void* arg)
{
    stage_t* stage = (stage_t*)arg;

    for (int i = 0; i < stage->n; i++)
    {
        pthread_mutex_lock(&stage->concert->stop_mutex);
        int stop = stage->concert->stop;
        pthread_mutex_unlock(&stage->concert->stop_mutex);

        if (stop == 1)
            break;

        int index = rand_r(&stage->seed) % stage->concert->discography->song_count;
        song_t* song = &stage->concert->discography->songs[index];
        int time_of_playing = rand_r(&stage->seed) % (MAX_DURATION - MIN_DURATION + 1) + MIN_DURATION;
        int wants_taylor = rand_r(&stage->seed) % 2;

        pthread_mutex_lock(&stage->concert->mutexes[index]);

        pthread_mutex_lock(&stage->concert->stop_mutex);
        stop = stage->concert->stop;

        if (stop == 1)
        {
            pthread_mutex_unlock(&stage->concert->stop_mutex);
            pthread_mutex_unlock(&stage->concert->mutexes[index]);
            break;
        }

        int with_taylor = 0;

        if (wants_taylor == 1)
        {
            int result = pthread_mutex_trylock(&stage->concert->taylor_mutex);

            if (result == 0)
            {
                with_taylor = 1;
            }
            else if (result == EBUSY)
            {
                printf("[%d] Taylor is busy :(\n", stage->stage_id);
            }
            else
            {
                fprintf(stderr, "pthread_mutex_trylock error\n");
                pthread_mutex_unlock(&stage->concert->stop_mutex);
                pthread_mutex_unlock(&stage->concert->mutexes[index]);
                break;
            }
        }

        if (with_taylor == 1)
        {
            printf("[%d] Singing '%s' from '%s' with Taylor!\n", stage->stage_id, song->title, song->album);
        }
        else
        {
            printf("[%d] Singing '%s' from '%s'\n", stage->stage_id, song->title, song->album);
        }

        pthread_mutex_unlock(&stage->concert->stop_mutex);

        ms_sleep(time_of_playing);

        if (with_taylor == 1)
        {
            printf("[%d] Finished '%s' from '%s' with Taylor!\n", stage->stage_id, song->title, song->album);
            pthread_mutex_unlock(&stage->concert->taylor_mutex);
        }
        else
        {
            printf("[%d] Finished '%s' from '%s'\n", stage->stage_id, song->title, song->album);
        }

        pthread_mutex_unlock(&stage->concert->mutexes[index]);
    }

    printf("[%d] See you next time!\n", stage->stage_id);
    return NULL;
}

int main(int argc, char* argv[])
{
    if (argc != 4)
        usage(argv[0]);
    int a = atoi(argv[1]);  // albums
    int s = atoi(argv[2]);  // stages
    int n = atoi(argv[3]);  // songs per stage
    if (a < 1 || a > MAX_ALBUMS || s <= 0 || n <= 0)
        usage(argv[0]);
    concert_t concert;
    concert.discography = load_discography(a);
    if (concert.discography == NULL)
        ERR("load_discography");
    stage_t* stages = malloc(sizeof(stage_t) * s);
    if (stages == NULL)
        ERR("malloc");
    for (int i = 0; i < s; i++)
    {
        stages[i].stage_id = i + 1;
        stages[i].concert = &concert;
        stages[i].seed = i + 1;
        stages[i].n = n;
    }
    concert.mutexes = malloc(sizeof(pthread_mutex_t) * concert.discography->song_count);
    if (concert.mutexes == NULL)
    {
        free(stages);
        free_discography(concert.discography);
        ERR("malloc");
    }
    for (int i = 0; i < concert.discography->song_count; i++)
    {
        if (pthread_mutex_init(&concert.mutexes[i], NULL) != 0)
        {
            fprintf(stderr, "pthread_mutex_init error\n");
            return EXIT_FAILURE;
        }
    }
    if (pthread_mutex_init(&concert.taylor_mutex, NULL) != 0)
    {
        fprintf(stderr, "pthread_mutex_init error\n");
        return EXIT_FAILURE;
    }
    sigemptyset(&concert.mask);
    sigaddset(&concert.mask, SIGINT);
    sigaddset(&concert.mask, SIGQUIT);
    if (pthread_sigmask(SIG_BLOCK, &concert.mask, NULL) != 0)
    {
        fprintf(stderr, "pthread_sigmask error\n");
        exit(EXIT_FAILURE);
    }
    if (pthread_mutex_init(&concert.stop_mutex, NULL) != 0)
    {
        fprintf(stderr, "pthread_mutex_init error\n");
        return EXIT_FAILURE;
    }
    pthread_t signal_tid;
    if (pthread_create(&signal_tid, NULL, signal_worker, &concert) != 0)
    {
        fprintf(stderr, "pthread_create error\n");
        exit(EXIT_FAILURE);
    }

    for (int i = 0; i < s; i++)
    {
        if (pthread_create(&stages[i].tid, NULL, stage_worker, &stages[i]) != 0)
        {
            fprintf(stderr, "pthread_create error\n");
            free_discography(concert.discography);
            return EXIT_FAILURE;
        }
    }

    // if (pthread_create(&concert.concert_tid, NULL, worker, &concert) != 0)
    // {
    //     fprintf(stderr, "pthread_create error\n");
    //     free_discography(concert.discography);
    //     return EXIT_FAILURE;
    // }
    // if (pthread_join(concert.concert_tid, NULL) != 0)
    // {
    //     fprintf(stderr, "pthread_join error\n");
    //     return EXIT_FAILURE;
    // }

    for (int i = 0; i < s; i++)
    {
        if (pthread_join(stages[i].tid, NULL) != 0)
        {
            fprintf(stderr, "pthread_join error\n");
            return EXIT_FAILURE;
        }
    }

    if (pthread_mutex_destroy(
        &concert.taylor_mutex) != 0)
    {
        fprintf(stderr,"pthread_mutex_destroy error\n");
        return EXIT_FAILURE;
    }
    if (pthread_mutex_destroy(&concert.stop_mutex) != 0)
    {
        fprintf(stderr, "pthread_mutex_destroy error\n");
        return EXIT_FAILURE;
    }
    for (int i = 0; i < concert.discography->song_count; i++)
    {
        if (pthread_mutex_destroy(&concert.mutexes[i]) != 0)
        {
            fprintf(stderr, "pthread_mutex_destroy error\n");
            return EXIT_FAILURE;
        }
    }
    free(concert.mutexes);
    free(stages);
    free_discography(concert.discography);
    return EXIT_SUCCESS;
}
