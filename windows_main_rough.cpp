#include<windows.h>
#include<process.h>
#include<cstdio>
#include<cstring>
#include<vector>

const int W = 6;

struct Car{
    int id;
    char dir;
    int g; //greutate
    bool amb; //in varianta ineficienta, amb va fi mereu false
    DWORD arriveMs; //cand ajunge masina la pod
    DWORD crossMs; //cat dureaza sa treaca podul
    HANDLE event; //evenimentul pe care asteapta masina sa treaca podul
};


//starea partajata
HANDLE hMutex;
int carsOnBridge = 0;
int weightOnBridge = 0;
char dirOnBridge = 0;
std::vector<Car*> waiting;

FILE* logFile;
LARGE_INTEGER t0, freq;

//functia de logging
long long nowUs(){
    LARGE_INTEGER t;
    QueryPerformanceCounter(&t);
    return (t.QuadPart - t0.QuadPart) * 1000000LL / freq.QuadPart;
}

void logEvent(const Car* c, const char* event){
    fprintf(logFile, "%lld %d %c %d %s %s %d\n",
        nowUs(), c->id, c->dir, c->g, event,
        (c->amb ? "AMB" : "NORM"), weightOnBridge);
}

//conditia de intrare
bool canEnter(const Car* c){
    if(carsOnBridge == 0) return true;
    return dirOnBridge==c->dir && weightOnBridge + c->g <= W;
}

void enter(Car* c){
    carsOnBridge++;
    weightOnBridge += c->g;
    dirOnBridge = c->dir;
    logEvent(c, "ENTER");
}

//functie prin care mutex-ul admite masinile care pot intra
void admit(){
    bool progress = true;
    while(progress){
        progress = false;
        for(size_t i = 0; i < waiting.size();){
            auto car = waiting[i];
            if(canEnter(car)){
                enter(car);
                waiting.erase(waiting.begin() + i);
                SetEvent(car->event);
                progress = true;
            }else{
                i++;
            }
        }
    }
}

//firul unei masini
unsigned __stdcall carThread(void* arg){
    Car* c = (Car*)arg;

    WaitForSingleObject(hMutex, INFINITE);
    logEvent(c, "REQ");
    bool mustWait = !canEnter(c);
    if(mustWait) waiting.push_back(c);
    else enter(c);
    ReleaseMutex(hMutex);

    //asteapta pana poate intra
    if(mustWait) WaitForSingleObject(c->event, INFINITE);

    //la traversare, enter a fost facut prin apelul la admit()
    Sleep(c->crossMs);

    //iesire
    WaitForSingleObject(hMutex, INFINITE);
    carsOnBridge--;
    weightOnBridge -= c->g;
    logEvent(c, "EXIT");
    admit();
    ReleaseMutex(hMutex);
    return 0;
}

//scenarii codate ca functii

std::vector<Car> cars;

void addCar(int dir, int g, DWORD arriveMs, DWORD crossMs){
    Car c;
    c.id = (int)waiting.size() + 1;
    c.dir = dir;
    c.g = g;
    c.amb = false;
    c.arriveMs = arriveMs;
    c.crossMs = crossMs;
    c.event = NULL;
    cars.push_back(c);
}

void randomScenario(int n){
    srand(GetTickCount());
    for(int i = 0; i < n; ++i){
        addCar(rand()%2 ? 'N' : 'S', rand()%3 + 1, rand()%2000, 
        rand()%250 + 50);
    }
}

void oppositeSidesScenario(){
    for(int i = 0; i < 50; ++i) addCar('N', 1, i*30, 200);
    addCar('S', 1, 70, 200);
}

void heavyCarsScenario(){
    addCar('N', 2, 0, 300);
    addCar('N', 2, 0, 300);
    addCar('N', 3, 10, 300); //introducem o masina grea
    for(int i = 0; i < 40; i++) addCar('N', 1, 20 + i*40, 300); 
    //masinile acestea vor trece inaintea masinii grele    
}

int main(int argc, char** argv){
    const char* mode = argc > 1 ? argv[1] : "random";
    if(!strcmp(mode, "opposite")) oppositeSidesScenario();
    else if(!strcmp(mode, "heavy")) heavyCarsScenario();
    else                            randomScenario(argc > 2 ? atoi(argv[2]) : 100);

    if(!strcmp(mode, "random")){
        logFile = fopen("rough_random_bridge.log", "w");
    }else if(!strcmp(mode, "opposite")){
        logFile = fopen("rough_opposite_bridge.log", "w");
    } else {
        logFile = fopen("rough_heavy_bridge.log", "w");
    }
    
    if(!logFile){
        perror("bridge.log");
        return 1;
    }

    hMutex = CreateMutex(NULL, FALSE, NULL);
    if(!hMutex){
        perror("CreateMutex");
        return 1;
    }

    for(auto& c: cars)
        c.event = CreateEvent(NULL, FALSE, FALSE, NULL);

    QueryPerformanceFrequency(&freq);
    QueryPerformanceCounter(&t0);

    std::vector<HANDLE> threads;
    for(auto& c: cars)
        threads.push_back((HANDLE)_beginthreadex(NULL, 0, carThread, &c, 0, NULL));


    for(auto h: threads) WaitForSingleObject(h, INFINITE);

    for(auto& c: cars) CloseHandle(c.event);
    CloseHandle(hMutex);
    fclose(logFile);
    printf("Gata. %d masini, log in file\n", (int) cars.size());
    return 0;
}