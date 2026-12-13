Nume: Fira-Slavu Rares-Florin
Grupa: CR3.1B

# Podul cu greutate limitata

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
4. bridge.log - fisierul de log

# Cum sunt respectate regulile f) si g)? 

In cadrul structurii Car am folosit doua contoare, `oppPassed` pentru a numara masinile care au cerut accesul dupa instanta si au trecut inaintea ei si `samePassed` pentru aceeasi logica dar pe sensul de mers al masinii. Ordinea in care s-a cerut accesul e data de contorul `reqNo`. Cand o masina intra, contoarele cresc pentru toate masinile care asteapta si au cerut accesul inaintea ei. Inainte sa intre, X verifica daca a ajuns la valoarea maxima `oppPassed`/`samePassed` a vreunei masini din lista de asteptare. Daca da, X nu intra.

Pentru f am numarat doar masinile care au cerut accesul dupa masina care asteapta, deoarece, daca s-ar numara toate masinile care intra dupa cerere, regula nu s-ar mai putea respecta: daca ar astepta simultan cate 6 masini pe fiecare sens, ultima care intra are cel putin 6 masini din sens opus intrate inaintea ei oricum ar fi ordonate.

De ce trec toate masinile: masina care asteapta de cel mai mult timp nu poate fi depasita de mai mult de K sau P ori. Dupa aceea nu mai intra masini de pe sensul care o blocheaza, podul este gol, si poate intra. Ambulantele au prioritate: cat timp asteapta o ambulanta, nicio masina normala nu intra. Ambulantele respecta doar criteriile a si b, conditiile f si g aplicandu-se separat ambulantelor intre ele, respectiv masinilor normale intre ele.

Regula e) împiedica asteptarea inutila: o masina care nu are niciun motiv să astepte intra imediat. Regulile f) și g) impiedica infometarea, pentru ca o masina poate fi depasita de un numar limitat de ori. Tot ele, împreună cu faptul că pe un pod gol încape orice masina, garanteaza ca nu apare deadlock: masina care asteapta de cel mai mult timp ajunge mereu sa intre.

La sfârșitul fiecărei secțiuni critice nu rămâne în listă nicio mașină care are voie să intre. După fiecare ieșire, funcția `admit()` reia verificarea listei până când nu mai poate admite pe nimeni, iar o mașină nouă intră direct dacă are voie.
