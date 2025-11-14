// shm_processes.c

#include <stdio.h>
#include <stdlib.h>
#include <sys/types.h>
#include <sys/ipc.h>
#include <sys/shm.h>
#include <unistd.h>
#include <sys/wait.h>
#include <semaphore.h>
#include <fcntl.h>      // O_CREAT, O_EXCL
#include <sys/stat.h>   // mode constants
#include <time.h>
#include <errno.h>

#define SEM_NAME "bank_semaphore"

int main(int argc, char *argv[])
{
    int    ShmID;
    int   *BankAccount;
    pid_t  pid;
    sem_t *mutex;

    // Create shared memory for ONE int: the BankAccount
    ShmID = shmget(IPC_PRIVATE, sizeof(int), IPC_CREAT | 0666);
    if (ShmID < 0) {
        perror("shmget error");
        exit(1);
    }
    printf("Server has received a shared memory for BankAccount...\n");

    BankAccount = (int *) shmat(ShmID, NULL, 0);
    if ((void *)BankAccount == (void *)-1) {
        perror("shmat error");
        exit(1);
    }
    printf("Server has attached the shared memory...\n");

    // Initialize BankAccount
    *BankAccount = 0;
    printf("Initial BankAccount balance = $%d\n", *BankAccount);

    // Create / open named semaphore for mutual exclusion
    // Initial value 1 -> acts as a mutex
    if ((mutex = sem_open(SEM_NAME, O_CREAT, 0644, 1)) == SEM_FAILED) {
        perror("semaphore initialization");
        // Clean up shared memory before exiting
        shmdt((void *)BankAccount);
        shmctl(ShmID, IPC_RMID, NULL);
        exit(1);
    }

    printf("Server is about to fork a child process...\n");

    // Seed RNG differently in each process
    srand(time(NULL));

    pid = fork();
    if (pid < 0) {
        perror("fork error");
        shmdt((void *)BankAccount);
        shmctl(ShmID, IPC_RMID, NULL);
        sem_close(mutex);
        sem_unlink(SEM_NAME);
        exit(1);
    }
    else if (pid == 0) {
        // =======================
        // Child Process: Student
        // =======================
        srand(time(NULL) ^ getpid()); // extra randomness per process

        while (1) {
            // Sleep random 0–5 seconds
            sleep(rand() % 6);

            printf("Poor Student: Attempting to Check Balance\n");
            sem_wait(mutex);

            int localBalance = *BankAccount;
            int r = rand();  // random decision

            if (r % 2 == 0) {
                // Attempt to withdraw
                int need = (rand() % 50) + 1;  // 1–50
                printf("Poor Student needs $%d\n", need);

                if (need <= localBalance) {
                    localBalance -= need;
                    *BankAccount = localBalance;
                    printf("Poor Student: Withdraws $%d / Balance = $%d\n",
                           need, localBalance);
                } else {
                    printf("Poor Student: Not Enough Cash ($%d)\n",
                           localBalance);
                }
            } else {
                // Just check the last balance
                printf("Poor Student: Last Checking Balance = $%d\n",
                       localBalance);
            }

            sem_post(mutex);
        }

        // (Unreachable in this assignment, but kept for completeness)
        shmdt((void *)BankAccount);
        sem_close(mutex);
        exit(0);
    }
    else {
        // =======================
        // Parent Process: Dad
        // =======================
        srand(time(NULL) ^ getpid());

        while (1) {
            // Sleep random 0–5 seconds
            sleep(rand() % 6);

            printf("Dear Old Dad: Attempting to Check Balance\n");
            sem_wait(mutex);

            int localBalance = *BankAccount;
            int r = rand();

            if (r % 2 == 0) {
                // Even -> maybe deposit, depending on localBalance
                if (localBalance < 100) {
                    int amount = (rand() % 101); // 0–100
                    if (amount % 2 == 0 && amount > 0) {
                        localBalance += amount;
                        *BankAccount = localBalance;
                        printf("Dear Old Dad: Deposits $%d / Balance = $%d\n",
                               amount, localBalance);
                    } else {
                        printf("Dear Old Dad: Doesn't have any money to give\n");
                    }
                } else {
                    printf("Dear Old Dad: Thinks Student has enough Cash ($%d)\n",
                           localBalance);
                }
            } else {
                // Odd -> just check balance
                printf("Dear Old Dad: Last Checking Balance = $%d\n",
                       localBalance);
            }

            sem_post(mutex);
        }

        // (Unreachable normally – you kill the parent with a signal)
        shmdt((void *)BankAccount);
        shmctl(ShmID, IPC_RMID, NULL);
        sem_close(mutex);
        sem_unlink(SEM_NAME);
        exit(0);
    }
}