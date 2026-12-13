//pentru varianta finala, am luat copy-paste codul din varianta initiala,
//pentru a evidentia modificarile aduse pentru a rezolva toate cerintele

#include<windows.h>
#include<process.h>
#include<cstdio>
#include<cstring>
#include<vector>

const int W = 6;
const int K = 5;
const int P = 3;

struct Car{
    int id;
    char dir;
    int g; //greutate
    bool amb; //in varianta ineficienta, amb va fi mereu false
    DWORD arriveMs; //cand ajunge masina la pod
    DWORD crossMs; //cat dureaza sa treaca podul
    
    long long reqNo; //al catelea request este masina
    int oppPassed; //cate masini au trecut din directia opusa
    int samePassed; //cate masini au trecut din aceeasi directie

    HANDLE event; //evenimentul pe care asteapta masina sa treaca podul
};


//starea partajata
HANDLE hMutex;
int carsOnBridge = 0;
int weightOnBridge = 0;
char dirOnBridge = 0;
long long nextReqNo = 0; //adaugat pentru a numara cererile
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

//conditiile de intrare

//conditia de intrare pentru cerintele a si b
bool fitsOnBridge(const Car* c){
    if(carsOnBridge == 0) return true;
    return dirOnBridge==c->dir && weightOnBridge + c->g <= W;
}

bool ambulanceWaiting(){
    for(auto c: waiting) if(c->amb) return true;
    return false;
}

bool passes(const Car* x, const Car* y){
    return x != y && y-> reqNo < x->reqNo && y->amb == x->amb;
}

//acum pentru a putea intra verificam toate conditiile cerute in enunt
bool canEnter(const Car* c){
    if(!fitsOnBridge(c)) return false;
    if(ambulanceWaiting() && !c->amb) return false;
    for(auto x: waiting){
        if(!passes(c, x)) continue;
        if(x->dir != c->dir && x->oppPassed >= K) return false;
        if(x->dir == c->dir && x->samePassed >= P) return false;
    }
    return true;
}


void enter(Car* c){
    //verificam daca putem depasii
    for(auto x: waiting){
        if(!passes(c, x)) continue;
        if(x->dir != c->dir) 
            x->oppPassed++;
        else
            x->samePassed++;
    }
    carsOnBridge++;
    weightOnBridge += c->g;
    dirOnBridge = c->dir;
    logEvent(c, "ENTER");
}

//functie prin care admitem masinile care pot intra
void admit(){
    bool progress = true;
    while(progress){
        progress = false;
        for(size_t i = 0; i < waiting.size(); i++){
            auto car = waiting[i];
            if(canEnter(car)){
                waiting.erase(waiting.begin() + i);
                enter(car);
                SetEvent(car->event);
                progress = true;
                break; //deoarece putem depasii, trebuie sa reluam verificarea de la start
            }
        }
    }
}

//firul unei masini
unsigned __stdcall carThread(void* arg){
    Car* c = (Car*)arg;
    Sleep(c->arriveMs);

    //cerere de acces
    WaitForSingleObject(hMutex, INFINITE);
    c->reqNo = nextReqNo++;
    c->oppPassed = c->samePassed = 0;
    logEvent(c, "REQ");
    bool mustWait = !canEnter(c);
    if(mustWait) waiting.push_back(c);
    else enter(c);
    ReleaseMutex(hMutex);


    if(mustWait) WaitForSingleObject(c->event, INFINITE);

    //traversare fara mutex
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

void addCar(int dir, int g, bool amb, DWORD arriveMs, DWORD crossMs){
    Car c;
    c.id = (int)waiting.size() + 1;
    c.dir = dir;
    c.g = g;
    c.amb = amb;
    c.arriveMs = arriveMs;
    c.crossMs = crossMs;
    c.event = NULL;
    cars.push_back(c);
}

void randomScenario(int n){
    srand(GetTickCount());
    for(int i = 0; i < n; ++i){
        addCar(rand()%2 ? 'N' : 'S', rand()%3 + 1, rand()%10 == 0, rand()%2000, 
        rand()%250 + 50);
    }
}

void oppositeSidesScenario(){
    for(int i = 0; i < 50; ++i) addCar('N', 1, i%15==13, i*30, 200);
    addCar('S', 1, false, 70, 200);
}

void heavyCarsScenario(){
    addCar('N', 2, false, 0, 300);
    addCar('N', 2, false, 0, 300);
    addCar('N', 4, false, 10, 300);
    for(int i = 0; i < 40; i++) addCar('N', 1, false, 20 + i*40, 300);     
}

//scenariu cu ambulante de parti opuse ale podului
void ambScenario(){
    for(int i = 0; i < 30; i++)
        addCar(i%2 ? 'N' : 'S', 1 + i % 3, false, i*20, 150);
    addCar('N', 3, true, 100, 150);
    addCar('S', 2, true, 120, 150);
    addCar('N', 1, true, 300, 150);
}

int main(int argc, char** argv){
    const char* mode = argc > 1 ? argv[1] : "random";
    if(!strcmp(mode, "opposite")) oppositeSidesScenario();
    else if(!strcmp(mode, "heavy")) heavyCarsScenario();
    else if(!strcmp(mode, "ambulance")) ambScenario();
    else                            randomScenario(argc > 2 ? atoi(argv[2]) : 100);

    if(!strcmp(mode, "random")){
        logFile = fopen("random_bridge.log", "w");
    }else if(!strcmp(mode, "opposite")){
        logFile = fopen("opposite_bridge.log", "w");
    } else if(!strcmp(mode, "ambulance")){
        logFile = fopen("ambulance_bridge.log", "w");
    } else {
        logFile = fopen("heavy_bridge.log", "w");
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


    for(auto h: threads){
      WaitForSingleObject(h, INFINITE);
      CloseHandle(h);  
    } 

    for(auto& c: cars) CloseHandle(c.event);
    CloseHandle(hMutex);
    fclose(logFile);
    printf("Gata. %d masini, log in file\n", (int) cars.size());
    return 0;
}