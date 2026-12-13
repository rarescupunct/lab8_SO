Nume: Fira-Slavu Rares-Florin
Grupa: CR3.1B

Tema: Podul cu greutate limitata

Mecanismele de sincronizare permise:
-pthread_mutex, pthread_cond (Linux)
-CreateEvent, mutex (Windows)

Variabilele folosite:
W = 6
K = 5
P = 3

Continutul directorului:

1. windows_main_rough - varianta initiala a programului, fara protectie impotriva starvation
2. windows_main - varianta finala a problemei, implementata pentru Windows
3. linux_main - varianta finala a problemei, implementata pentru Windows