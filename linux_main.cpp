//pentru varianta finala, am luat copy-paste codul din varianta initiala,
//pentru a evidentia modificarile aduse pentru a rezolva toate cerintele
#include <pthread.h>
#include <unistd.h>
#include <time.h>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <vector>

const int W = 6;
const int K = 5;
const int P = 3;

struct Car{
    int id;
    char dir;
    int g; //greutate
    bool amb; //in varianta ineficienta, amb va fi mereu false
    unsigned arriveMs; //cand ajunge masina la pod
    unsigned crossMs; //cat dureaza sa treaca podul
    
    long long reqNo; //al catelea request este masina
    int oppPassed; //cate masini au trecut din directia opusa
    int samePassed; //cate masini au trecut din aceeasi directie

    pthread_cond_t event; //evenimentul pe care asteapta masina sa treaca podul
    bool admitted;//flag setat de cel care o lasa pe pod
};


//starea partajata
pthread_mutex_t mutex = PTHREAD_MUTEX_INITIALIZER;
int carsOnBridge = 0;
int weightOnBridge = 0;
char dirOnBridge = 0;
long long nextReqNo = 0; //adaugat pentru a numara cererile
std::vector<Car*> waiting;

FILE* logFile;
timspec t0;

//functia de logging
long long nowUs(){
    timspec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return (t.tv_sec - t0.tv_sec) * 1000000LL + (t.tv_nsec - t0.tv_nsec) / 1000;
}

void logEvent(const Car* c, const char* event){
    fprintf(logFile, "%lld %d %c %d %s %s %d\n",
        nowUs(), c->id, c->dir, c->g,
        (c->amb ? "AMB" : "NORM"), event, weightOnBridge);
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
                c->admitted = true;
                pthread_cond_signal(&car->event);
                progress = true;
                break; //deoarece putem depasii, trebuie sa reluam verificarea de la start
            }
        }
    }
}

//firul unei masini
void* carThread(void* arg){
    Car* c = (Car*)arg;
    usleep(c->arriveMs * 1000); // Convert milliseconds to seconds

    //cerere de acces
    pthread_mutex_lock(&mutex);
    c->reqNo = nextReqNo++;
    c->oppPassed = c->samePassed = 0;
    logEvent(c, "REQ");
    bool mustWait = !canEnter(c);
    if(mustWait){
        waiting.push_back(c);
        while(!c->admitted)
            pthread_cond_wait(&c->event, &mutex);
    } 
    else enter(c);
    pthread_mutex_unlock(&mutex);


    usleep(c->crossMs * 1000); // Convert milliseconds to seconds

    //iesire
    pthread_mutex_lock(&mutex);
    carsOnBridge--;
    weightOnBridge -= c->g;
    logEvent(c, "EXIT");
    admit();
    pthread_mutex_unlock(&mutex);
    return 0;
}

//scenarii codate ca functii

std::vector<Car> cars;

void addCar(int dir, int g, bool amb, unsigned arriveMs, unsigned crossMs){
    Car c;
    c.id = (int)cars.size() + 1;
    c.dir = dir;
    c.g = g;
    c.amb = amb;
    c.arriveMs = arriveMs;
    c.crossMs = crossMs;
    c.event = NULL;
    cars.push_back(c);
}

void randomScenario(int n){
    srand((unsigned)time(NULL));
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

    logFile = fopen("bridge.log", "w");
    
    if(!logFile){
        perror("bridge.log");
        return 1;
    }


    for(auto& c: cars)
        c.event = pthread_cond_init(&c.cv, NULL);
    
    clock_gettime(CLOCK_MONOTONIC, &t0);
    
    std::vector<pthread_t> threads(cars.size());
    for(size_t i = 0; i < cars.size(); i++){
        pthread_create(&threads[i], NULL, carThread, &cars[i]);
    }

    for(auto h: threads){
      pthread_join(h, NULL);
    } 

    for(auto& c: cars) pthread_cond_destroy(&c.cv);
    pthread_mutex_destroy(&mutex);
    fclose(logFile);
    printf("Gata. %d masini, log in file\n", (int) cars.size());
    return 0;
}
