// snow_city.cpp - БЕСКОНЕЧНЫЙ МИР с процедурной генерацией
#ifdef _WIN32
    #include <windows.h>
#endif

#include <GL/glew.h>
#include <GL/freeglut.h>
#include <iostream>
#include <vector>
#include <memory>
#include <cmath>
#include <random>
#include <string>
#include <map>
#include <unordered_map>
#include <functional>
#include <algorithm>

#include <fstream>
#include <sstream>
#include <iomanip>
#include <ctime>
#ifndef M_PI
    #define M_PI 3.14159265358979323846
#endif

#define MAX_MOUSE_DELTA 500.0f  // Максимальное смещение мыши за кадр
#define MOUSE_SMOOTHING 0.85f   // Сглаживание резких движений
// ============================================================================
// Математика
// ============================================================================
struct Vec3 {
    float x, y, z;
    
    Vec3(float x = 0, float y = 0, float z = 0) : x(x), y(y), z(z) {}
    
    Vec3 operator+(const Vec3& v) const { return {x + v.x, y + v.y, z + v.z}; }
    Vec3 operator-(const Vec3& v) const { return {x - v.x, y - v.y, z - v.z}; }
    Vec3 operator*(float s) const { return {x * s, y * s, z * s}; }
    
    Vec3& operator+=(const Vec3& v) { x += v.x; y += v.y; z += v.z; return *this; }
    Vec3& operator-=(const Vec3& v) { x -= v.x; y -= v.y; z -= v.z; return *this; }
    
    friend Vec3 operator*(float s, const Vec3& v) { return {v.x * s, v.y * s, v.z * s}; }
    
    float length() const { return std::sqrt(x*x + y*y + z*z); }
    Vec3 normalized() const { 
        float len = length();
        return len > 0 ? Vec3(x/len, y/len, z/len) : Vec3(0, 0, 0);
    }
    
    Vec3 cross(const Vec3& v) const {
        return {y * v.z - z * v.y, z * v.x - x * v.z, x * v.y - y * v.x};
    }
    
    float dot(const Vec3& v) const {
        return x * v.x + y * v.y + z * v.z;
    }
};

// Координаты чанка (целочисленные)
struct ChunkCoord {
    int x, z;
    
    bool operator==(const ChunkCoord& other) const {
        return x == other.x && z == other.z;
    }
    
    bool operator<(const ChunkCoord& other) const {
        if (x != other.x) return x < other.x;
        return z < other.z;
    }
};

// Хэш для unordered_map
namespace std {
    template<>
    struct hash<ChunkCoord> {
        size_t operator()(const ChunkCoord& c) const {
            return hash<int>()(c.x) ^ (hash<int>()(c.z) << 1);
        }
    };
}

enum LODLevel {
    LOD_HIGH = 0,    // Близко: полная детализация
    LOD_MEDIUM = 1,  // Средне: упрощённая модель
    LOD_LOW = 2,     // Далеко: очень простая
    LOD_CULLED = 3   // За пределами видимости
};

struct LODSettings {
    float highDistance = 30.0f;
    float mediumDistance = 60.0f;
    float lowDistance = 100.0f;
    float cullDistance = 150.0f;
};

// ============================================================================
// СИСТЕМА БИОМОВ
// ============================================================================
enum BiomeType {
    CITY_CENTER,      // 0-100м: плотная застройка
    CITY_OUTSKIRTS,   // 100-200м: редкие здания
    TRANSITION,       // 200-250м: смешанная зона
    FOREST_EDGE,      // 250-350м: редкий лес
    DEEP_FOREST       // 350+м: густой лес
};

enum CameraMode {
    CAMERA_FIRST_PERSON,
    CAMERA_SPECTATOR
};

// ============================================================================
// 📊 LOGGING & METRICS SYSTEM
// ============================================================================

// Уровни логирования
enum LogLevel {
    LOG_DEBUG,
    LOG_INFO,
    LOG_WARNING,
    LOG_ERROR
};

// ============================================================================
// Logger - Запись в файл и консоль
// ============================================================================
class Logger {
private:
    std::ofstream logFile;
    std::string filename;
    LogLevel minLevel;
    bool logToConsole;
    bool logToFile;
    
    std::string getCurrentTimestamp() const {
        time_t now = time(nullptr);
        tm* timeinfo = localtime(&now);
        
        char buffer[80];
        strftime(buffer, sizeof(buffer), "%Y-%m-%d %H:%M:%S", timeinfo);
        return std::string(buffer);
    }
    
    std::string levelToString(LogLevel level) const {
        switch(level) {
            case LOG_DEBUG:   return "[DEBUG]";
            case LOG_INFO:    return "[INFO] ";
            case LOG_WARNING: return "[WARN] ";
            case LOG_ERROR:   return "[ERROR]";
            default:          return "[?????]";
        }
    }
    
    std::string levelToEmoji(LogLevel level) const {
        switch(level) {
            case LOG_DEBUG:   return "🔍";
            case LOG_INFO:    return "ℹ️ ";
            case LOG_WARNING: return "⚠️ ";
            case LOG_ERROR:   return "❌";
            default:          return "❓";
        }
    }
    
public:
    Logger(const std::string& filename = "winterfall.log", 
           LogLevel minLevel = LOG_INFO,
           bool console = true,
           bool file = true)
        : filename(filename), minLevel(minLevel), 
          logToConsole(console), logToFile(file) {
        
        if (logToFile) {
            logFile.open(filename, std::ios::out | std::ios::app);
            if (logFile.is_open()) {
                logFile << "\n";
                logFile << "========================================\n";
                logFile << "Session started: " << getCurrentTimestamp() << "\n";
                logFile << "========================================\n";
                logFile.flush();
            }
        }
    }
    
    ~Logger() {
        if (logFile.is_open()) {
            logFile << "========================================\n";
            logFile << "Session ended: " << getCurrentTimestamp() << "\n";
            logFile << "========================================\n\n";
            logFile.close();
        }
    }
    
    void log(LogLevel level, const std::string& message) {
        if (level < minLevel) return;
        
        std::string timestamp = getCurrentTimestamp();
        std::string levelStr = levelToString(level);
        std::string emoji = levelToEmoji(level);
        
        // Консоль
        if (logToConsole) {
            std::cout << emoji << " " << message << std::endl;
        }
        
        // Файл
        if (logToFile && logFile.is_open()) {
            logFile << timestamp << " " << levelStr << " " << message << "\n";
            logFile.flush();
        }
    }
    
    void debug(const std::string& msg) { log(LOG_DEBUG, msg); }
    void info(const std::string& msg) { log(LOG_INFO, msg); }
    void warning(const std::string& msg) { log(LOG_WARNING, msg); }
    void error(const std::string& msg) { log(LOG_ERROR, msg); }
    
    // Логирование с форматированием
    template<typename... Args>
    void logf(LogLevel level, const std::string& format, Args... args) {
        char buffer[1024];
        snprintf(buffer, sizeof(buffer), format.c_str(), args...);
        log(level, std::string(buffer));
    }
};

// ============================================================================
// BiomeStats - Статистика по биомам
// ============================================================================
struct BiomeStats {
    std::string name;
    float timeSpent;      // Секунды
    int visitCount;       // Количество посещений
    float lastVisitTime;  // Когда последний раз был
    
    BiomeStats(const std::string& n = "Unknown") 
        : name(n), timeSpent(0), visitCount(0), lastVisitTime(0) {}
    
    float getPercentage(float totalTime) const {
        return totalTime > 0 ? (timeSpent / totalTime) * 100.0f : 0.0f;
    }
};

// ============================================================================
// MetricsCollector - Сбор метрик
// ============================================================================
class MetricsCollector {
private:
    Logger& logger;
    
    // Таймеры
    float metricsTimer;
    float metricsInterval;
    float sessionTime;
    
    // Статистика по биомам
    std::map<BiomeType, BiomeStats> biomeStats;
    BiomeType currentBiome;
    float biomeEnterTime;
    
    // Performance метрики
    int frameCount;
    float fpsSum;
    int fpsReadings;
    
    // Мир
    int maxChunks;
    int maxBirds;
    int maxSnowParticles;
    
    std::string biomeToString(BiomeType biome) const {
        switch(biome) {
            case CITY_CENTER:    return "City Center";
            case CITY_OUTSKIRTS: return "City Outskirts";
            case TRANSITION:     return "Transition Zone";
            case FOREST_EDGE:    return "Forest Edge";
            case DEEP_FOREST:    return "Deep Forest";
            default:             return "Unknown";
        }
    }
    
    void initBiomeStats() {
        biomeStats[CITY_CENTER] = BiomeStats("City Center");
        biomeStats[CITY_OUTSKIRTS] = BiomeStats("City Outskirts");
        biomeStats[TRANSITION] = BiomeStats("Transition Zone");
        biomeStats[FOREST_EDGE] = BiomeStats("Forest Edge");
        biomeStats[DEEP_FOREST] = BiomeStats("Deep Forest");
    }
    
public:
    MetricsCollector(Logger& log, float interval = 30.0f) 
        : logger(log), metricsTimer(0), metricsInterval(interval),
          sessionTime(0), currentBiome(CITY_CENTER), biomeEnterTime(0),
          frameCount(0), fpsSum(0), fpsReadings(0),
          maxChunks(0), maxBirds(0), maxSnowParticles(0) {
        
        initBiomeStats();
        logger.info("📊 MetricsCollector initialized (interval: " + 
                   std::to_string((int)interval) + "s)");
    }
    
    void update(float dt, BiomeType biome, const Vec3& playerPos, 
                int chunks, int birds, int snowParticles, int fps) {
        
        sessionTime += dt;
        metricsTimer += dt;
        
        // Обновляем статистику биома
        if (biome != currentBiome) {
            // Сохраняем время в предыдущем биоме
            float timeInBiome = sessionTime - biomeEnterTime;
            biomeStats[currentBiome].timeSpent += timeInBiome;
            
            // Переходим в новый биом
            currentBiome = biome;
            biomeEnterTime = sessionTime;
            biomeStats[currentBiome].visitCount++;
            biomeStats[currentBiome].lastVisitTime = sessionTime;
            
            logger.info("🌍 Biome changed: " + biomeToString(biome));
        }
        
        // Собираем FPS
        fpsSum += fps;
        fpsReadings++;
        frameCount++;
        
        // Отслеживаем максимумы
        if (chunks > maxChunks) maxChunks = chunks;
        if (birds > maxBirds) maxBirds = birds;
        if (snowParticles > maxSnowParticles) maxSnowParticles = snowParticles;
        
        // Периодический отчёт
        if (metricsTimer >= metricsInterval) {
            generateReport(playerPos, chunks, birds, snowParticles, fps);
            metricsTimer = 0;
        }
    }
    
    void generateReport(const Vec3& playerPos, int chunks, int birds, 
                       int snowParticles, int currentFPS) {
        
        // Обновляем время в текущем биоме
        float timeInCurrentBiome = sessionTime - biomeEnterTime;
        biomeStats[currentBiome].timeSpent += timeInCurrentBiome;
        biomeEnterTime = sessionTime;
        
        float avgFPS = fpsReadings > 0 ? fpsSum / fpsReadings : 0;
        
        logger.log(LOG_INFO, "");
        logger.log(LOG_INFO, "========================================");
        logger.log(LOG_INFO, "📊 METRICS REPORT");
        logger.log(LOG_INFO, "========================================");
        
        // Время сессии
        int minutes = (int)(sessionTime / 60);
        int seconds = (int)sessionTime % 60;
        logger.logf(LOG_INFO, "⏱️  Session time: %dm %ds", minutes, seconds);
        
        // Текущая позиция
        logger.logf(LOG_INFO, "📍 Player position: (%.1f, %.1f, %.1f)", 
                   playerPos.x, playerPos.y, playerPos.z);
        
        // Текущий биом
        logger.log(LOG_INFO, "🌍 Current biome: " + biomeToString(currentBiome));
        
        // Статистика по биомам
        logger.log(LOG_INFO, "");
        logger.log(LOG_INFO, "🗺️  Biome Statistics:");
        
        for (const auto& [biome, stats] : biomeStats) {
            if (stats.timeSpent > 0) {
                float percentage = stats.getPercentage(sessionTime);
                int mins = (int)(stats.timeSpent / 60);
                int secs = (int)stats.timeSpent % 60;
                
                logger.logf(LOG_INFO, "   %s: %dm %ds (%.1f%%) - visited %d times",
                           stats.name.c_str(), mins, secs, percentage, stats.visitCount);
            }
        }
        
        // Performance
        logger.log(LOG_INFO, "");
        logger.log(LOG_INFO, "⚡ Performance:");
        logger.logf(LOG_INFO, "   FPS: %d (avg: %.1f)", currentFPS, avgFPS);
        logger.logf(LOG_INFO, "   Chunks: %d (max: %d)", chunks, maxChunks);
        logger.logf(LOG_INFO, "   Birds: %d (max: %d)", birds, maxBirds);
        logger.logf(LOG_INFO, "   Snow particles: %d (max: %d)", 
                   snowParticles, maxSnowParticles);
        
        logger.log(LOG_INFO, "========================================");
        logger.log(LOG_INFO, "");
        
        // Сброс счётчиков FPS
        fpsSum = 0;
        fpsReadings = 0;
    }
    
    void generateFinalReport() {
        logger.log(LOG_INFO, "");
        logger.log(LOG_INFO, "========================================");
        logger.log(LOG_INFO, "📊 FINAL SESSION REPORT");
        logger.log(LOG_INFO, "========================================");
        
        int totalMinutes = (int)(sessionTime / 60);
        int totalSeconds = (int)sessionTime % 60;
        logger.logf(LOG_INFO, "⏱️  Total session time: %dm %ds", 
                   totalMinutes, totalSeconds);
        
        logger.log(LOG_INFO, "");
        logger.log(LOG_INFO, "🗺️  Time spent in biomes:");
        
        // Сортируем по времени (больше → меньше)
        std::vector<std::pair<BiomeType, BiomeStats>> sorted;
        for (const auto& pair : biomeStats) {
            sorted.push_back(pair);
        }
        std::sort(sorted.begin(), sorted.end(), 
                 [](const auto& a, const auto& b) {
                     return a.second.timeSpent > b.second.timeSpent;
                 });
        
        for (const auto& [biome, stats] : sorted) {
            if (stats.timeSpent > 0) {
                float percentage = stats.getPercentage(sessionTime);
                int mins = (int)(stats.timeSpent / 60);
                int secs = (int)stats.timeSpent % 60;
                
                logger.logf(LOG_INFO, "   %s: %dm %ds (%.1f%%)",
                           stats.name.c_str(), mins, secs, percentage);
            }
        }
        
        logger.log(LOG_INFO, "");
        logger.log(LOG_INFO, "📈 Peak values:");
        logger.logf(LOG_INFO, "   Max chunks: %d", maxChunks);
        logger.logf(LOG_INFO, "   Max birds: %d", maxBirds);
        logger.logf(LOG_INFO, "   Max snow particles: %d", maxSnowParticles);
        
        logger.log(LOG_INFO, "========================================");
    }
    
    void setInterval(float seconds) {
        metricsInterval = seconds;
        logger.logf(LOG_INFO, "📊 Metrics interval set to %.0f seconds", seconds);
    }
    
    float getSessionTime() const { return sessionTime; }
    const BiomeStats& getBiomeStats(BiomeType biome) const {
        return biomeStats.at(biome);
    }
};
// ============================================================================
// DATA-DRIVEN DESIGN: Конфигурация игры
// ============================================================================
struct GameConfig {
    struct DisplayConfig {
        int width = 1280;
        int height = 720;
        int windowedWidth = 1280;   // ← ДОБАВЬ (сохранение размеров)
    int windowedHeight = 720;
        std::string title = "Infinite Snowy City";
        float fov = 60.0f;
        float nearPlane = 0.1f;
        float farPlane = 1000.0f;
        bool fullscreen = false;
    } display;
    
    struct PlayerConfig {
        float moveSpeed = 5.0f;
        float mouseSensitivity = 0.05f;
        float height = 1.7f;
        float radius = 0.5f;
    } player;
    
    struct SnowConfig {
        int particleCount = 5000;
        float spawnRadius = 50.0f;
        float fallSpeed = 2.0f;
        float windStrength = 0.5f;
        float particleSize = 0.1f;
    } snow;
    
    struct WorldConfig {
        int chunkSize = 50;              // Размер чанка
        int renderDistance = 3;          // Радиус видимости в чанках
        int maxCachedChunks = 50;        // Макс количество чанков в памяти
        int buildingsPerChunk = 5;       // Зданий на чанк
        float fadeInTime = 1.0f;         // Время появления зданий (секунды)
        float fadeOutTime = 0.5f;        // Время исчезновения
        unsigned int worldSeed = 12345;  // Seed для процедурной генерации
        float spawnSafeZone = 15.0f;   // Безопасная зона вокруг спавна
    } world;
    
    struct BuildingConfig {
        float minHeight = 5.0f;
        float maxHeight = 25.0f;
        float minSize = 3.0f;
        float maxSize = 8.0f;
    } building;
    
    struct FogConfig {
        float r = 0.2f, g = 0.25f, b = 0.35f;
    } fogColor;
    
    float ambientLight = 0.3f;
};

// ============================================================================
// SOLID: Базовые интерфейсы
// ============================================================================
class IUpdatable {
public:
    virtual ~IUpdatable() = default;
    virtual void update(float deltaTime) = 0;
};

class IRenderable {
public:
    virtual ~IRenderable() = default;
    virtual void render() const = 0;
};

class IComponent : public IUpdatable, public IRenderable {
public:
    virtual ~IComponent() = default;
};

// ============================================================================
// Frustum Culling
// ============================================================================
struct Plane {
    Vec3 normal;
    float distance;
    
    Plane() : normal(0, 1, 0), distance(0) {}
    
    void set3Points(const Vec3& v1, const Vec3& v2, const Vec3& v3) {
        Vec3 aux1 = v2 - v1;
        Vec3 aux2 = v3 - v1;
        normal = aux1.cross(aux2).normalized();
        distance = -(normal.dot(v1));
    }
    
    float distanceToPoint(const Vec3& point) const {
        return normal.dot(point) + distance;
    }
};

class Frustum {
private:
    enum {
        TOP = 0, BOTTOM, LEFT, RIGHT, NEARP, FARP
    };
    
    Plane planes[6];
    Vec3 ntl, ntr, nbl, nbr; // near top/bottom left/right
    Vec3 ftl, ftr, fbl, fbr; // far top/bottom left/right
    float nearD, farD, ratio, angle, tang;
    float nw, nh, fw, fh;
    
public:
    void updateFrustum(const Vec3& camPos, const Vec3& camForward, 
                       const Vec3& camUp, float fov, float aspectRatio, 
                       float nearDist, float farDist) {
        
        nearD = nearDist;
        farD = farDist;
        ratio = aspectRatio;
        angle = fov * 0.5f;
        tang = tan(angle * M_PI / 180.0f);
        
        nh = nearD * tang;
        nw = nh * ratio;
        fh = farD * tang;
        fw = fh * ratio;
        
        Vec3 right = camForward.cross(camUp).normalized();
        Vec3 nc = camPos + camForward * nearD;
        Vec3 fc = camPos + camForward * farD;
        
        // Near plane corners
        ntl = nc + camUp * nh - right * nw;
        ntr = nc + camUp * nh + right * nw;
        nbl = nc - camUp * nh - right * nw;
        nbr = nc - camUp * nh + right * nw;
        
        // Far plane corners
        ftl = fc + camUp * fh - right * fw;
        ftr = fc + camUp * fh + right * fw;
        fbl = fc - camUp * fh - right * fw;
        fbr = fc - camUp * fh + right * fw;
        
        // Compute planes
        planes[TOP].set3Points(ntr, ntl, ftl);
        planes[BOTTOM].set3Points(nbl, nbr, fbr);
        planes[LEFT].set3Points(ntl, nbl, fbl);
        planes[RIGHT].set3Points(nbr, ntr, fbr);
        planes[NEARP].set3Points(ntl, ntr, nbr);
        planes[FARP].set3Points(ftr, ftl, fbl);
    }
    
    bool sphereInFrustum(const Vec3& center, float radius) const {
        for (int i = 0; i < 6; i++) {
            if (planes[i].distanceToPoint(center) < -radius) {
                return false;
            }
        }
        return true;
    }
    
    bool boxInFrustum(const Vec3& min, const Vec3& max) const {
        for (int i = 0; i < 6; i++) {
            Vec3 pVertex(min.x, min.y, min.z);
            
            if (planes[i].normal.x >= 0) pVertex.x = max.x;
            if (planes[i].normal.y >= 0) pVertex.y = max.y;
            if (planes[i].normal.z >= 0) pVertex.z = max.z;
            
            if (planes[i].distanceToPoint(pVertex) < 0) {
                return false;
            }
        }
        return true;
    }
};

// ============================================================================
// ТОЧКИ ГОРОДОВ (для диаграммы Вороного)
// ============================================================================
struct CityPoint {
    Vec3 position;
    std::string name;
    float size;
    unsigned int seed;
    
    CityPoint(const Vec3& pos, const std::string& n, float s, unsigned int sd)
        : position(pos), name(n), size(s), seed(sd) {}
};

// ============================================================================
// БЕСКОНЕЧНЫЙ менеджер городов (Voronoi)
// ============================================================================
class InfiniteCityManager {
private:
    unsigned int worldSeed;
    float cityGridSize;
    float citySpawnChance;
    mutable std::unordered_map<std::string, CityPoint> cityCache;
    
    std::string getCityGridKey(int gridX, int gridZ) const {
        return std::to_string(gridX) + "," + std::to_string(gridZ);
    }
    
    unsigned int hashGridCoord(int gridX, int gridZ) const {
        unsigned int hash = worldSeed;
        hash ^= gridX * 73856093;
        hash ^= gridZ * 19349663;
        return hash;
    }
    
    bool shouldHaveCity(int gridX, int gridZ) const {
        unsigned int hash = hashGridCoord(gridX, gridZ);
        std::mt19937 rng(hash);
        std::uniform_real_distribution<float> dist(0.0f, 1.0f);
        return dist(rng) < citySpawnChance;
    }
    
    CityPoint generateCityForGrid(int gridX, int gridZ) const {
        unsigned int seed = hashGridCoord(gridX, gridZ);
        std::mt19937 rng(seed);
        
        std::uniform_real_distribution<float> posDist(-cityGridSize * 0.3f, cityGridSize * 0.3f);
        std::uniform_real_distribution<float> sizeDist(100.0f, 200.0f);
        
        Vec3 basePos(gridX * cityGridSize, 0, gridZ * cityGridSize);
        // ← ДОБАВЬ ПРОВЕРКУ:
    Vec3 cityPos;
    if (gridX == 0 && gridZ == 0) {
        // Центральный город СТРОГО в центре
        cityPos = basePos;
        std::cout << "🏛️ Central city fixed at origin" << std::endl;
    } else {
        // Остальные города со смещением
        cityPos = basePos + Vec3(posDist(rng), 0, posDist(rng));
    }
        
        std::vector<std::string> names = {
            "Северный", "Южный", "Восточный", "Западный",
            "Старый", "Новый", "Дальний", "Верхний"
        };
        
        std::vector<std::string> suffixes = {
            "город", "форт", "порт", "град"
        };
        
        std::uniform_int_distribution<int> nameDist(0, names.size() - 1);
        std::uniform_int_distribution<int> suffDist(0, suffixes.size() - 1);
        
        std::string name = names[nameDist(rng)] + " " + suffixes[suffDist(rng)];
        
        if (gridX == 0 && gridZ == 0) {
            name = "Центральный город";
        }
        
        float size = sizeDist(rng);

        // ← ДОБАВЬ ДЛЯ ЦЕНТРАЛЬНОГО ГОРОДА:
    if (gridX == 0 && gridZ == 0) {
        size = 200.0f; // Максимальный размер для центрального города
    }
        
        return CityPoint(cityPos, name, size, seed);
    }
    
public:
    InfiniteCityManager(unsigned int seed, float gridSize = 1000.0f, float spawnChance = 0.3f)
        : worldSeed(seed), cityGridSize(gridSize), citySpawnChance(spawnChance) {
        
        std::cout << "🌍 Voronoi city system enabled!" << std::endl;
        std::cout << "   Grid: " << cityGridSize << "m, Chance: " << (spawnChance * 100) << "%" << std::endl;
        
        // Гарантируем центральный город
        getCityAt(Vec3(0, 0, 0));
    }
    
    const CityPoint* getCityAt(const Vec3& worldPos) const {
    int gridX = (int)std::floor(worldPos.x / cityGridSize);
    int gridZ = (int)std::floor(worldPos.z / cityGridSize);
    
    std::string key = getCityGridKey(gridX, gridZ);
    
    auto it = cityCache.find(key);
    if (it != cityCache.end()) {
        return &it->second;
    }
    
    if ((gridX == 0 && gridZ == 0) || shouldHaveCity(gridX, gridZ)) {
        CityPoint city = generateCityForGrid(gridX, gridZ);
        
        // ИСПОЛЬЗУЕМ emplace вместо operator[]
        auto [inserted_it, success] = cityCache.emplace(key, city);
        
        std::cout << "🏙️ " << city.name << " at (" << (int)city.position.x << ", " << (int)city.position.z << ")" << std::endl;
        
        return &inserted_it->second;
    }
    
    return nullptr;
    }
    
    // VORONOI: найти ближайший город
    const CityPoint* findNearestCity(const Vec3& worldPos) const {
        int centerGridX = (int)std::floor(worldPos.x / cityGridSize);
        int centerGridZ = (int)std::floor(worldPos.z / cityGridSize);
        
        const CityPoint* nearest = nullptr;
        float minDist = std::numeric_limits<float>::max();
        
        // Проверяем 3x3 сетку вокруг точки
        for (int dx = -1; dx <= 1; ++dx) {
            for (int dz = -1; dz <= 1; ++dz) {
                int gridX = centerGridX + dx;
                int gridZ = centerGridZ + dz;
                
                Vec3 cellCenter(gridX * cityGridSize, 0, gridZ * cityGridSize);
                const CityPoint* city = getCityAt(cellCenter);
                
                if (city) {
                    float dist = (city->position - worldPos).length();
                    if (dist < minDist) {
                        minDist = dist;
                        nearest = city;
                    }
                }
            }
        }
        
        return nearest;
    }
    
    void cleanDistantCache(const Vec3& playerPos, float maxDistance = 3000.0f) {
        std::vector<std::string> toRemove;
        
        for (const auto& [key, city] : cityCache) {
            if ((city.position - playerPos).length() > maxDistance) {
                toRemove.push_back(key);
            }
        }
        
        for (const auto& key : toRemove) {
            cityCache.erase(key);
        }
        
        if (!toRemove.empty()) {
            std::cout << "🗑️ Cleaned " << toRemove.size() << " cities from cache" << std::endl;
        }
    }
    
    int getCachedCityCount() const { return cityCache.size(); }
};



// ============================================================================
// СИСТЕМА ПОГОДЫ
// ============================================================================
struct WeatherParams {
    Vec3 windDirection;    // Направление ветра
    float windStrength;    // Сила (0=штиль, 1=шторм)
    float gustiness;       // Порывистость
    float turbulence;      // Турбулентность
    
    WeatherParams() 
        : windDirection(1, 0, 0.3f), windStrength(0.3f), 
          gustiness(0.2f), turbulence(0.1f) {}
};

class WeatherSystem {
private:
    WeatherParams current;
    WeatherParams target;
    float transitionSpeed;
    float gustTimer;
    float gustPhase;
    float baseWindStrength; // ← ДОБАВЬ (сохраняем базовое значение)
    
public:
    WeatherSystem() : transitionSpeed(2.0f), gustTimer(0), gustPhase(0) {
        // НАЧИНАЕМ СО ШТИЛЯ!
        current.windStrength = 0.15f;  // ← Было 0.3, теперь штиль
        current.gustiness = 0.05f;     // ← Было 0.2
        current.turbulence = 0.02f;    // ← Было 0.1
        
        target = current;
        baseWindStrength = current.windStrength;
        
        std::cout << "🌤️ Weather initialized: CALM" << std::endl;
    }
    
    void update(float dt) {
        gustTimer += dt;
        
        // Плавный переход К БАЗОВОМУ ЗНАЧЕНИЮ
        baseWindStrength += (target.windStrength - baseWindStrength) * transitionSpeed * dt;
        current.gustiness += (target.gustiness - current.gustiness) * transitionSpeed * dt;
        current.turbulence += (target.turbulence - current.turbulence) * transitionSpeed * dt;
        
        Vec3 delta = target.windDirection - current.windDirection;
        current.windDirection += delta * (transitionSpeed * 0.5f * dt);
        current.windDirection = current.windDirection.normalized();
        
        // ============================================
        // ПОРЫВЫ: НЕ МОДИФИЦИРУЕМ baseWindStrength!
        // ============================================
        if (current.gustiness > 0.05f) {
            gustPhase += dt * (1.0f + current.gustiness * 2.0f);
            float gust = sin(gustPhase) * 0.5f + 0.5f; // 0.0 - 1.0
            
            // Применяем порыв К КОПИИ, не к базе!
            current.windStrength = baseWindStrength * (1.0f + gust * current.gustiness * 0.5f);
        } else {
            // Нет порывов - используем базовое значение
            current.windStrength = baseWindStrength;
        }
        
        // Турбулентность (случайные завихрения)
        if (current.turbulence > 0.05f && (rand() % 100) < 3) {
            float angleOffset = ((rand() % 200) - 100) / 100.0f * current.turbulence * M_PI;
            float currentAngle = atan2(current.windDirection.z, current.windDirection.x);
            currentAngle += angleOffset;
            current.windDirection = Vec3(cos(currentAngle), 0, sin(currentAngle));
        }
    }
    
    void setCalm() {
        target.windStrength = 0.08f;    // ← Очень слабый
        target.gustiness = 0.02f;
        target.turbulence = 0.01f;
        std::cout << "🌤️ Weather → CALM (wind " << (int)(target.windStrength * 100) << "%)" << std::endl;
    }
    
    void setWindy() {
        target.windStrength = 0.5f;
        target.gustiness = 0.3f;
        target.turbulence = 0.15f;
        std::cout << "💨 Weather → WINDY (wind " << (int)(target.windStrength * 100) << "%)" << std::endl;
    }
    
    void setStorm() {
        target.windStrength = 0.95f;
        target.gustiness = 0.7f;
        target.turbulence = 0.5f;
        std::cout << "⛈️ Weather → STORM! (wind " << (int)(target.windStrength * 100) << "%)" << std::endl;
    }
    
    void cycleWeather() {
        if (target.windStrength < 0.3f) {
            setWindy();
        } else if (target.windStrength < 0.7f) {
            setStorm();
        } else {
            setCalm();
        }
    }
    
    const WeatherParams& getParams() const { return current; }
    Vec3 getWindForce() const { return current.windDirection * current.windStrength; }
    
    // ← ДОБАВЬ для дебага:
    float getBaseWindStrength() const { return baseWindStrength; }
};

// ============================================================================
// ЛЕТАЮЩИЙ МУСОР
// ============================================================================
enum DebrisType {
    PAPER,          // Бумага - лёгкая
    PLASTIC_BAG,    // Пакет - очень лёгкий
    CAN,            // Банка - тяжёлая
    LEAF            // Лист
};

struct DebrisParticle {
    Vec3 position;
    Vec3 velocity;
    Vec3 rotation;
    Vec3 rotationSpeed;
    
    DebrisType type;
    float mass;
    float size;
    float airResistance;
    bool onGround;
    float lifetime;
    float groundTimer; // Сколько лежит на земле
    
    DebrisParticle(const Vec3& pos, DebrisType t) 
        : position(pos), velocity(0, 0, 0),
          rotation(rand() % 360, rand() % 360, rand() % 360),
          rotationSpeed((rand() % 100 - 50) / 10.0f, (rand() % 100 - 50) / 10.0f, (rand() % 100 - 50) / 10.0f),
          type(t), onGround(false), lifetime(0), groundTimer(0) {
        
        switch(type) {
            case PAPER:
                mass = 0.05f; size = 0.15f; airResistance = 0.85f; break;
            case PLASTIC_BAG:
                mass = 0.02f; size = 0.25f; airResistance = 0.95f; break;
            case CAN:
                mass = 0.3f; size = 0.08f; airResistance = 0.25f; break;
            case LEAF:
                mass = 0.01f; size = 0.1f; airResistance = 0.75f; break;
        }
    }
    
    void update(float dt, const WeatherParams& w) {
        lifetime += dt;
        
        Vec3 windForce = w.windDirection * w.windStrength * (1.0f / mass) * airResistance;
        
        if (onGround) {
            groundTimer += dt;
            velocity.y = 0;
            
            // Трение
            float friction = (type == CAN) ? 0.4f : 0.8f;
            velocity.x *= (1.0f - friction * dt * 3.0f);
            velocity.z *= (1.0f - friction * dt * 3.0f);
            
            // Ветер толкает по земле
            velocity += Vec3(windForce.x, 0, windForce.z) * dt * 8.0f;
            
            // Взлёт при сильном ветре
            if (w.windStrength > 0.6f && mass < 0.1f) {
                if ((rand() % 1000) < (w.windStrength - 0.5f) * 30.0f) {
                    velocity.y = 1.5f + (rand() % 100) / 30.0f;
                    onGround = false;
                    groundTimer = 0;
                }
            }
            
            // Вращение на земле (медленное)
            if (velocity.length() > 0.1f) {
                rotation.y += velocity.length() * dt * 30.0f;
            }
        } else {
            // В ВОЗДУХЕ
            
            // Гравитация
            velocity.y -= 9.8f * mass * dt;
            
            // Ветер
            velocity += windForce * dt * 12.0f;
            
            // Сопротивление воздуха
            velocity.x *= (1.0f - airResistance * dt * 1.5f);
            velocity.z *= (1.0f - airResistance * dt * 1.5f);
            
            // Турбулентность
            if (w.turbulence > 0.1f) {
                velocity.x += ((rand() % 200) - 100) / 100.0f * w.turbulence * dt * 3.0f;
                velocity.z += ((rand() % 200) - 100) / 100.0f * w.turbulence * dt * 3.0f;
            }
            
            // Вращение в полёте (быстрое)
            rotation += rotationSpeed * velocity.length() * dt * 50.0f;
        }
        
        // Движение
        position += velocity * dt;
        
        // Проверка земли
        if (position.y <= 0) {
            position.y = 0;
            
            if (!onGround && velocity.y < -0.5f) {
                // Отскок
                velocity.y *= -(0.2f / (mass * 2.0f));
                if (velocity.y < 0.3f) {
                    velocity.y = 0;
                    onGround = true;
                }
            } else {
                velocity.y = 0;
                onGround = true;
            }
        }
    }
    
    void render() const {
        glPushMatrix();
        glTranslatef(position.x, position.y, position.z);
        
        glRotatef(rotation.x, 1, 0, 0);
        glRotatef(rotation.y, 0, 1, 0);
        glRotatef(rotation.z, 0, 0, 1);
        
        glDisable(GL_LIGHTING);
        
        switch(type) {
            case PAPER:
                glColor3f(0.9f, 0.9f, 0.85f);
                glutSolidSphere(size, 6, 5);
                break;
                
            case PLASTIC_BAG:
                glEnable(GL_BLEND);
                glColor4f(0.85f, 0.85f, 0.85f, 0.7f);
                glScalef(size * 2, size * 0.3f, size * 2);
                glutSolidCube(1.0f);
                glDisable(GL_BLEND);
                break;
                
            case CAN:
                glColor3f(0.7f, 0.15f, 0.15f);
                glRotatef(90, 1, 0, 0);
                glutSolidCone(size * 0.8f, size * 2.0f, 8, 2);
                break;
                
            case LEAF:
                glColor3f(0.6f, 0.45f, 0.25f);
                glBegin(GL_TRIANGLES);
                glVertex3f(0, 0, size); glVertex3f(size * 0.5f, 0, 0); glVertex3f(0, 0, -size);
                glVertex3f(0, 0, size); glVertex3f(-size * 0.5f, 0, 0); glVertex3f(0, 0, -size);
                glEnd();
                break;
        }
        
        glEnable(GL_LIGHTING);
        glPopMatrix();
    }
    
    bool shouldRemove(const Vec3& playerPos, float maxDist) const {
        return (position - playerPos).length() > maxDist || 
               lifetime > 90.0f || 
               (onGround && groundTimer > 30.0f);
    }
};

class DebrisSystem {
private:
    std::vector<DebrisParticle> particles;
    const WeatherSystem& weather;
    Vec3 playerPos;
    float spawnTimer;
    int maxParticles;
    
public:
    DebrisSystem(const WeatherSystem& w, int maxCount = 120) 
        : weather(w), playerPos(0, 0, 0), spawnTimer(0), maxParticles(maxCount) {}
    
    void setPlayerPosition(const Vec3& pos) { playerPos = pos; }
    
    void update(float dt) {
        const WeatherParams& w = weather.getParams();
        
        for (auto& p : particles) {
            p.update(dt, w);
        }
        
        particles.erase(
            std::remove_if(particles.begin(), particles.end(),
                [this](const DebrisParticle& p) { return p.shouldRemove(playerPos, 70.0f); }),
            particles.end()
        );
        
        spawnTimer += dt;
        float spawnRate = 0.4f + w.windStrength * 3.0f;
        
        if (spawnTimer > (1.0f / spawnRate) && particles.size() < maxParticles) {
            spawnTimer = 0;
            spawnDebris(w);
        }
    }
    
    void spawnDebris(const WeatherParams& w) {
        Vec3 spawnOffset = w.windDirection * -45.0f;
        spawnOffset.y = 0;
        
        Vec3 spawnPos = playerPos + spawnOffset;
        spawnPos.x += (rand() % 100 - 50) / 4.0f;
        spawnPos.z += (rand() % 100 - 50) / 4.0f;
        
        DebrisType type;
        if (w.windStrength > 0.6f) {
            // Шторм - всё летает
            int r = rand() % 10;
            if (r < 4) type = PLASTIC_BAG;
            else if (r < 7) type = PAPER;
            else if (r < 9) type = LEAF;
            else type = CAN;
            spawnPos.y = 0.5f + (rand() % 100) / 40.0f;
        } else {
            // Штиль/ветер - больше на земле
            int r = rand() % 10;
            if (r < 3) type = PAPER;
            else if (r < 5) type = LEAF;
            else if (r < 8) type = CAN;
            else type = PLASTIC_BAG;
            spawnPos.y = (w.windStrength > 0.3f) ? (rand() % 50) / 100.0f : 0;
        }
        
        particles.emplace_back(spawnPos, type);
        particles.back().velocity = w.windDirection * w.windStrength * 2.5f;
    }
    
    void render() const {
        for (const auto& p : particles) {
            p.render();
        }
    }
    
    int getCount() const { return particles.size(); }
};
// ============================================================================
// VORONOI BIOME MANAGER
// ============================================================================
class VoronoiBiomeManager {
private:
    InfiniteCityManager cityManager;
    
public:
    VoronoiBiomeManager(unsigned int seed) 
        : cityManager(seed, 1000.0f, 0.3f) {}
    
    BiomeType getBiomeAt(const Vec3& worldPos) const {
        // VORONOI: используем ближайший город!
        const CityPoint* nearestCity = cityManager.findNearestCity(worldPos);
        
        if (!nearestCity) {
            return DEEP_FOREST; // Нет городов рядом = дикий лес
        }
        
        float distToCity = (worldPos - nearestCity->position).length();
        float citySize = nearestCity->size;
        
        // Динамические границы биомов от размера города
        float centerRadius = citySize * 0.6f;
        float outskirtRadius = citySize;
        float transitionRadius = citySize + 50.0f;
        float forestEdgeRadius = citySize + 100.0f;
        
        if (distToCity < centerRadius) {
            return CITY_CENTER;
        } else if (distToCity < outskirtRadius) {
            return CITY_OUTSKIRTS;
        } else if (distToCity < transitionRadius) {
            return TRANSITION;
        } else if (distToCity < forestEdgeRadius) {
            return FOREST_EDGE;
        } else {
            return DEEP_FOREST;
        }
    }
    
    BiomeType getBiomeAtChunk(const ChunkCoord& coord, int chunkSize) const {
        Vec3 chunkCenter(
            coord.x * chunkSize + chunkSize / 2.0f,
            0,
            coord.z * chunkSize + chunkSize / 2.0f
        );
        return getBiomeAt(chunkCenter);
    }
    
    unsigned int getCitySeedAt(const Vec3& worldPos) const {
        const CityPoint* city = cityManager.findNearestCity(worldPos);
        return city ? city->seed : 12345;
    }
    
    std::string getNearestCityName(const Vec3& worldPos) const {
        const CityPoint* city = cityManager.findNearestCity(worldPos);
        return city ? city->name : "Дикая местность";
    }
    
    void cleanDistantCache(const Vec3& playerPos) {
        cityManager.cleanDistantCache(playerPos, 3000.0f);
    }
    
    void printStats() const {
        std::cout << "📊 Voronoi Stats: " << cityManager.getCachedCityCount() << " cities" << std::endl;
    }
};

// ============================================================================
// ДЕРЕВЬЯ
// ============================================================================
enum TreeType { PINE, SPRUCE, BIRCH };

struct Tree {
    Vec3 position;
    TreeType type;
    float height;
    float trunkRadius;
    float crownRadius;
    
    Tree(const Vec3& pos, TreeType t, float h) 
        : position(pos), type(t), height(h),
          trunkRadius(h * 0.05f), crownRadius(h * 0.25f) {}
    
    void render() const {
        glEnable(GL_LIGHTING);
        
        // Ствол
        if (type == BIRCH) {
            glColor3f(0.9f, 0.9f, 0.95f); // Белый
        } else {
            glColor3f(0.3f, 0.2f, 0.1f); // Коричневый
        }
        
        glPushMatrix();
        glTranslatef(position.x, 0, position.z);
        
        // Ствол из сегментов
        for (float y = 0; y < height * 0.6f; y += 0.5f) {
            glPushMatrix();
            glTranslatef(0, y, 0);
            glScalef(trunkRadius, 0.5f, trunkRadius);
            glutSolidCube(1.0);
            glPopMatrix();
        }
        
        // Крона
        float crownStart = height * 0.5f;
        
        if (type == PINE || type == SPRUCE) {
            // Конус для хвойных
            for (int i = 0; i < 5; i++) {
                float t = (float)i / 5;
                float y = crownStart + (height - crownStart) * t;
                float radius = crownRadius * (1.0f - t * 0.7f);
                
                if (i < 2) {
                    glColor3f(0.9f, 0.95f, 1.0f); // Снег сверху
                } else {
                    glColor3f(0.1f, 0.3f + i * 0.05f, 0.1f); // Зелёный
                }
                
                glPushMatrix();
                glTranslatef(0, y, 0);
                glutSolidSphere(radius, 8, 6);
                glPopMatrix();
            }
        } else {
            // Округлая крона для берёзы
            glColor3f(0.85f, 0.9f, 0.95f); // Заснеженная
            
            glPushMatrix();
            glTranslatef(0, crownStart + crownRadius, 0);
            glutSolidSphere(crownRadius, 10, 8);
            glPopMatrix();
            
            // Дополнительные "комки"
            for (int i = 0; i < 3; i++) {
                float angle = i * 2 * M_PI / 3;
                float offsetX = cos(angle) * crownRadius * 0.5f;
                float offsetZ = sin(angle) * crownRadius * 0.5f;
                
                glPushMatrix();
                glTranslatef(offsetX, crownStart + crownRadius * 0.8f, offsetZ);
                glutSolidSphere(crownRadius * 0.6f, 8, 6);
                glPopMatrix();
            }
        }
        
        glPopMatrix();
    }
};

// ============================================================================
// ПТИЦЫ
// ============================================================================
enum BirdState { 
    SITTING,        // Сидит на месте
    PECKING,        // Клюёт землю (новое!)
    HEAD_TURN,      // Вертит головой (новое!)
    WALKING,        // Ходит по земле
    ALERT,          // Насторожилась (игрок близко)
    TAKING_OFF,     // Взлетает
    FLYING_AWAY     // Улетает
};

enum BirdLocation {
    ON_GROUND,
    ON_ROOF_CENTER,
    ON_ROOF_EDGE
};

// ============================================================================
// 🏗️ ECS: БАЗОВЫЕ КОМПОНЕНТЫ
// ============================================================================

// ID сущности (уникальный идентификатор)
using EntityID = uint32_t;

// Компонент трансформации (позиция, поворот)
struct TransformComponent {
    Vec3 position;
    Vec3 rotation;
    Vec3 scale;
    
    TransformComponent(const Vec3& pos = Vec3(0,0,0))
        : position(pos), rotation(0,0,0), scale(1,1,1) {}
};

// Компонент физики (скорость, ускорение)
struct PhysicsComponent {
    Vec3 velocity;
    Vec3 acceleration;
    float mass;
    float drag; // Сопротивление воздуха
    bool onGround;
    
    PhysicsComponent(float m = 1.0f) 
        : velocity(0,0,0), acceleration(0,0,0), 
          mass(m), drag(0.98f), onGround(false) {}
};

// Компонент поведения птицы
struct BirdBehaviorComponent {
    BirdState state;
    BirdState previousState;
    BirdLocation location;
    
    float stateTimer;
    float stateTransition;
    
    Vec3 targetPosition;
    Vec3 currentDirection;
    Vec3 targetDirection;
    float directionSmoothness;
    
    float walkSpeed;
    float wingPhase;
    float walkTimer;
    float headTurnAngle;
    float targetHeadAngle;
    float peckPhase;
    
    float size;
    bool lookingAtMe;
    Vec3 buildingBounds;
    Vec3 buildingCenter;

    BirdBehaviorComponent() 
        : state(SITTING), previousState(SITTING), location(ON_GROUND),
          stateTimer(0), stateTransition(1.0f),
          currentDirection(1,0,0), targetDirection(1,0,0),
          directionSmoothness(0.08f), walkSpeed(1.0f),
          wingPhase(0), walkTimer(0), headTurnAngle(0),
          targetHeadAngle(0), peckPhase(0), size(0.25f),
          lookingAtMe(false), buildingBounds(0,0,0), buildingCenter(0,0,0) {}
};

// Компонент рендеринга (визуальные параметры)
struct RenderComponent {
    Vec3 color;
    float alpha;
    bool visible;
    
    RenderComponent() : color(0.3f, 0.28f, 0.26f), alpha(1.0f), visible(true) {}
};

// ============================================================================
// 🏗️ ECS: СИСТЕМА УПРАВЛЕНИЯ СУЩНОСТЯМИ
// ============================================================================
class EntityManager {
private:
    EntityID nextID;
    std::unordered_map<EntityID, TransformComponent> transforms;
    std::unordered_map<EntityID, PhysicsComponent> physics;
    std::unordered_map<EntityID, BirdBehaviorComponent> birdBehaviors;
    std::unordered_map<EntityID, RenderComponent> renders;
    
public:
    EntityManager() : nextID(1) {}
    
    EntityID createEntity() {
        return nextID++;
    }
    
    void destroyEntity(EntityID id) {
        transforms.erase(id);
        physics.erase(id);
        birdBehaviors.erase(id);
        renders.erase(id);
    }
    
    // Добавление компонентов
    void addTransform(EntityID id, const TransformComponent& comp) {
        transforms[id] = comp;
    }
    
    void addPhysics(EntityID id, const PhysicsComponent& comp) {
        physics[id] = comp;
    }
    
    void addBirdBehavior(EntityID id, const BirdBehaviorComponent& comp) {
        birdBehaviors[id] = comp;
    }
    
    void addRender(EntityID id, const RenderComponent& comp) {
        renders[id] = comp;
    }
    
    // Получение компонентов
    TransformComponent* getTransform(EntityID id) {
        auto it = transforms.find(id);
        return it != transforms.end() ? &it->second : nullptr;
    }
    
    PhysicsComponent* getPhysics(EntityID id) {
        auto it = physics.find(id);
        return it != physics.end() ? &it->second : nullptr;
    }
    
    BirdBehaviorComponent* getBirdBehavior(EntityID id) {
        auto it = birdBehaviors.find(id);
        return it != birdBehaviors.end() ? &it->second : nullptr;
    }
    
    RenderComponent* getRender(EntityID id) {
        auto it = renders.find(id);
        return it != renders.end() ? &it->second : nullptr;
    }
    
    // Получение всех птиц
    std::vector<EntityID> getAllBirds() {
        std::vector<EntityID> birds;
        for (const auto& [id, _] : birdBehaviors) {
            birds.push_back(id);
        }
        return birds;
    }
    
    int getBirdCount() const {
        return birdBehaviors.size();
    }
};

// ============================================================================
// 🏗️ ECS: СИСТЕМА ОБНОВЛЕНИЯ ПТИЦ
// ============================================================================
class BirdUpdateSystem {
private:
    EntityManager& entityManager;
    
    void pickNewWalkTarget(EntityID birdID) {
        auto* transform = entityManager.getTransform(birdID);
        auto* behavior = entityManager.getBirdBehavior(birdID);
        if (!transform || !behavior) return;
        
        if (behavior->location == ON_GROUND) {
            // Предпочитаем направление взгляда (±60° конус)
            float currentAngle = atan2(behavior->currentDirection.z, behavior->currentDirection.x);
            float angleVariation = ((rand() % 120) - 60) * M_PI / 180.0f;
            float angle = currentAngle + angleVariation;
            
            float dist = 3.0f + (rand() % 500) / 100.0f;
            
            behavior->targetPosition = Vec3(
                transform->position.x + cos(angle) * dist,
                0.0f,
                transform->position.z + sin(angle) * dist
            );
            
        } else if (behavior->location == ON_ROOF_CENTER || behavior->location == ON_ROOF_EDGE) {
            float currentAngle = atan2(behavior->currentDirection.z, behavior->currentDirection.x);
            float angleVariation = ((rand() % 90) - 45) * M_PI / 180.0f;
            float angle = currentAngle + angleVariation;
            
            float dist = 1.0f + (rand() % 200) / 100.0f;
            
            Vec3 offset(cos(angle) * dist, 0, sin(angle) * dist);
            behavior->targetPosition = transform->position + offset;
            
            // Ограничиваем границами крыши
            behavior->targetPosition.x = std::max(behavior->buildingCenter.x - behavior->buildingBounds.x, 
            //                                     ^^^^^^^^^^^^^^^^^^^^^^^^^ ЗАМЕНИ ТУТ
                                       std::min(behavior->buildingCenter.x + behavior->buildingBounds.x, 
                                       //       ^^^^^^^^^^^^^^^^^^^^^^^^^ И ТУТ
                                               behavior->targetPosition.x));
            behavior->targetPosition.z = std::max(behavior->buildingCenter.z - behavior->buildingBounds.z, 
            //                                     ^^^^^^^^^^^^^^^^^^^^^^^^^ И ТУТ
                                       std::min(behavior->buildingCenter.z + behavior->buildingBounds.z, 
                                       //       ^^^^^^^^^^^^^^^^^^^^^^^^^ И ТУТ
                                               behavior->targetPosition.z));
            behavior->targetPosition.y = behavior->buildingCenter.y;
            //                           ^^^^^^^^^^^^^^^^^^^^^^^^^ И ТУТ
        }
        
        Vec3 toTarget = behavior->targetPosition - transform->position;
        toTarget.y = 0;
        if (toTarget.length() > 0.1f) {
            behavior->targetDirection = toTarget.normalized();
        }
    }
    
    void changeState(EntityID birdID, BirdState newState) {
        auto* behavior = entityManager.getBirdBehavior(birdID);
        if (!behavior) return;
        
        if (behavior->state != newState) {
            behavior->previousState = behavior->state;
            behavior->state = newState;
            behavior->stateTransition = 0.0f;
            behavior->stateTimer = 0;
        }
    }
    
    void updateState(EntityID birdID, float dt, const Vec3& playerPos, const Vec3& playerForward) {
        auto* transform = entityManager.getTransform(birdID);
        auto* physics = entityManager.getPhysics(birdID);
        auto* behavior = entityManager.getBirdBehavior(birdID);
        
        if (!transform || !physics || !behavior) return;
        
        behavior->stateTimer += dt;
        behavior->stateTransition = std::min(1.0f, behavior->stateTransition + dt * 3.0f);
        
        // Плавный поворот направления
        if ((behavior->targetDirection - behavior->currentDirection).length() > 0.01f) {
            Vec3 delta = behavior->targetDirection - behavior->currentDirection;
            behavior->currentDirection += delta * behavior->directionSmoothness;
            behavior->currentDirection = behavior->currentDirection.normalized();
        }
        
        // Плавный поворот головы
        behavior->headTurnAngle += (behavior->targetHeadAngle - behavior->headTurnAngle) * 0.15f;
        
        // Проверка расстояния до игрока
        Vec3 toPlayer = transform->position - playerPos;
        float dist = toPlayer.length();
        
        // Проверка взгляда игрока
        behavior->lookingAtMe = false;
        if (dist < 40.0f && dist > 0.1f) {
            Vec3 dirToPlayer = toPlayer.normalized();
            float dotProduct = dirToPlayer.dot(playerForward);
            
            if (dotProduct > 0.94f && dist < 25.0f) {
                behavior->lookingAtMe = true;
                if (behavior->state == SITTING || behavior->state == WALKING || 
                    behavior->state == PECKING || behavior->state == HEAD_TURN) {
                    changeState(birdID, ALERT);
                }
            }
        }
        
        // Реакция на близость игрока
        if (behavior->state != TAKING_OFF && behavior->state != FLYING_AWAY) {
            if (dist < 2.5f) {
                changeState(birdID, TAKING_OFF);
            } else if (dist < 6.0f && behavior->location == ON_GROUND && behavior->state != ALERT) {
                changeState(birdID, ALERT);
                Vec3 awayDir = (transform->position - playerPos).normalized();
                behavior->targetPosition = transform->position + awayDir * 5.0f;
                behavior->targetPosition.y = 0;
                behavior->targetDirection = awayDir;
            }
        }
        
        // Логика по состояниям
        switch(behavior->state) {
            case SITTING:
                behavior->wingPhase += dt * 0.3f;
                
                if (behavior->stateTimer > 1.5f && (rand() % 100) < 15) {
                    changeState(birdID, HEAD_TURN);
                    behavior->targetHeadAngle = ((rand() % 100) - 50) * 1.5f;
                }
                else if (behavior->location == ON_GROUND && behavior->stateTimer > 2.0f && (rand() % 100) < 20) {
                    changeState(birdID, PECKING);
                }
                else if (behavior->location == ON_GROUND && behavior->stateTimer > 3.0f && (rand() % 100) < 25) {
                    changeState(birdID, WALKING);
                    pickNewWalkTarget(birdID);
                }
                break;
                
            case PECKING:
                behavior->peckPhase += dt * 6.0f;
                behavior->wingPhase = sin(behavior->peckPhase * 0.5f) * 0.2f;
                
                if (behavior->stateTimer > 2.0f + (rand() % 200) / 100.0f) {
                    if (rand() % 2 == 0) {
                        changeState(birdID, SITTING);
                    } else {
                        changeState(birdID, WALKING);
                        pickNewWalkTarget(birdID);
                    }
                }
                break;
                
            case HEAD_TURN:
                behavior->wingPhase += dt * 0.5f;
                
                if (behavior->stateTimer > 0.8f) {
                    behavior->targetHeadAngle = 0;
                    if (rand() % 2 == 0) {
                        changeState(birdID, SITTING);
                    } else {
                        changeState(birdID, WALKING);
                        pickNewWalkTarget(birdID);
                    }
                }
                break;
                
            case WALKING: {
                behavior->walkTimer += dt * 8.0f;
                behavior->wingPhase = sin(behavior->walkTimer) * 0.3f;
                
                Vec3 toTarget = behavior->targetPosition - transform->position;
                toTarget.y = 0;
                float distToTarget = toTarget.length();
                
                if (distToTarget > 0.3f) {
                    behavior->targetDirection = toTarget.normalized();
                    
                    Vec3 newPos = transform->position + behavior->currentDirection * behavior->walkSpeed * dt;
                    
                    // Проверка границ крыши
                    if (behavior->location == ON_ROOF_CENTER || behavior->location == ON_ROOF_EDGE) {
                        float roofMinX = behavior->buildingCenter.x - behavior->buildingBounds.x;
                        //               ^^^^^^^^^^^^^^^^^^^^^^^^^ ЗАМЕНИ ТУТ
                        float roofMaxX = behavior->buildingCenter.x + behavior->buildingBounds.x;
                        //               ^^^^^^^^^^^^^^^^^^^^^^^^^ И ТУТ
                        float roofMinZ = behavior->buildingCenter.z - behavior->buildingBounds.z;
                        //               ^^^^^^^^^^^^^^^^^^^^^^^^^ И ТУТ
                        float roofMaxZ = behavior->buildingCenter.z + behavior->buildingBounds.z;
                        //               ^^^^^^^^^^^^^^^^^^^^^^^^^ И ТУТ
                        
                        newPos.x = std::max(roofMinX, std::min(roofMaxX, newPos.x));
                        newPos.z = std::max(roofMinZ, std::min(roofMaxZ, newPos.z));
                        newPos.y = behavior->buildingCenter.y;
                        //        ^^^^^^^^^^^^^^^^^^^^^^^^^ И ТУТ
                    } else {
                        newPos.y = 0;
                    }
                    
                    transform->position = newPos;
                    physics->velocity = behavior->currentDirection * behavior->walkSpeed;
                } else {
                    physics->velocity = Vec3(0, 0, 0);
                    
                    int action = rand() % 3;
                    if (action == 0) {
                        changeState(birdID, SITTING);
                    } else if (action == 1 && behavior->location == ON_GROUND) {
                        changeState(birdID, PECKING);
                    } else {
                        changeState(birdID, HEAD_TURN);
                        behavior->targetHeadAngle = ((rand() % 100) - 50) * 1.5f;
                    }
                }
                
                if (behavior->stateTimer > 4.0f && (rand() % 100) < 10) {
                    changeState(birdID, SITTING);
                }
                break;
            }
                
            case ALERT:
                behavior->wingPhase += dt * 2.0f;
                behavior->targetHeadAngle = sin(behavior->stateTimer * 8.0f) * 30.0f;
                
                if (behavior->location == ON_GROUND) {
                    Vec3 toTarget = behavior->targetPosition - transform->position;
                    toTarget.y = 0;
                    float distToTarget = toTarget.length();
                    
                    if (distToTarget > 0.3f) {
                        behavior->targetDirection = toTarget.normalized();
                        transform->position += behavior->currentDirection * behavior->walkSpeed * 2.0f * dt;
                        transform->position.y = 0;
                        physics->velocity = behavior->currentDirection * behavior->walkSpeed * 2.0f;
                    }
                }
                
                if (dist > 10.0f && behavior->stateTimer > 1.5f) {
                    behavior->targetHeadAngle = 0;
                    changeState(birdID, (behavior->location == ON_GROUND) ? WALKING : SITTING);
                    if (behavior->state == WALKING) pickNewWalkTarget(birdID);
                }
                break;
                
            case TAKING_OFF:
                behavior->wingPhase += dt * 15.0f;
                behavior->directionSmoothness = 0.3f;
                
                if (behavior->stateTimer < 0.4f) {
                    float jumpForce = 10.0f * (1.0f - behavior->stateTimer / 0.4f);
                    transform->position.y += jumpForce * dt;
                } else {
                    changeState(birdID, FLYING_AWAY);
                    Vec3 awayDir = (transform->position - playerPos).normalized();
                    physics->velocity = awayDir * 12.0f + Vec3(0, 5.0f, 0);
                    behavior->targetDirection = awayDir;
                }
                break;
                
            case FLYING_AWAY:
                behavior->wingPhase += dt * 10.0f;
                behavior->directionSmoothness = 0.15f;
                
                Vec3 targetFlyPos = transform->position + Vec3(
                    (rand() % 100 - 50) * 2.0f, 
                    50.0f + (rand() % 30), 
                    (rand() % 100 - 50) * 2.0f
                );
                
                Vec3 toTarget = targetFlyPos - transform->position;
                float distToTarget = toTarget.length();
                
                if (distToTarget > 1.0f) {
                    behavior->targetDirection = toTarget.normalized();
                    physics->velocity = behavior->currentDirection * 15.0f + Vec3(0, 3.0f, 0);
                    transform->position += physics->velocity * dt;
                } else {
                    transform->position.y += 20.0f * dt;
                }
                break;
        }
    }
    
public:
    BirdUpdateSystem(EntityManager& em) : entityManager(em) {}
    
    void update(float dt, const Vec3& playerPos, const Vec3& playerForward) {
        auto birdIDs = entityManager.getAllBirds();
        
        for (EntityID id : birdIDs) {
            updateState(id, dt, playerPos, playerForward);
        }
    }
    
    void scareBySnowball(EntityID birdID, const Vec3& snowballPos) {
        auto* behavior = entityManager.getBirdBehavior(birdID);
        auto* transform = entityManager.getTransform(birdID);
        
        if (!behavior || !transform) return;
        if (behavior->state == FLYING_AWAY || behavior->state == TAKING_OFF) return;
        
        changeState(birdID, ALERT);
        
        Vec3 awayDir = (transform->position - snowballPos).normalized();
        behavior->targetPosition = transform->position + awayDir * 8.0f;
        behavior->targetDirection = awayDir;
    }
    
    void hitBySnowball(EntityID birdID) {
        changeState(birdID, TAKING_OFF);
    }
};

// ============================================================================
// 🏗️ ECS: СИСТЕМА РЕНДЕРИНГА ПТИЦ
// ============================================================================
class BirdRenderSystem {
private:
    EntityManager& entityManager;
    
    void renderBird(EntityID birdID) const {
        auto* transform = entityManager.getTransform(birdID);
        auto* behavior = entityManager.getBirdBehavior(birdID);
        auto* render = entityManager.getRender(birdID);
        auto* physics = entityManager.getPhysics(birdID);
        
        if (!transform || !behavior || !render) return;
        if (!render->visible) return;
        if (transform->position.y > 200.0f) return;
        
        glPushMatrix();
        glTranslatef(transform->position.x, transform->position.y, transform->position.z);
        
        // Плавный поворот тела по направлению движения
        if (behavior->currentDirection.length() > 0.1f) {
            float angle = atan2(behavior->currentDirection.x, behavior->currentDirection.z) * 180.0f / M_PI;
            glRotatef(-angle, 0, 1, 0);
            
            if (behavior->state == FLYING_AWAY || behavior->state == TAKING_OFF) {
                Vec3 dir = physics->velocity.normalized();
                float pitch = asin(std::max(-1.0f, std::min(1.0f, dir.y))) * 180.0f / M_PI;
                glRotatef(pitch, 1, 0, 0);
            }
        }
        
        // Анимация ходьбы - покачивание тела
        if (behavior->state == WALKING || behavior->state == ALERT) {
            float bob = sin(behavior->walkTimer) * 0.05f;
            glTranslatef(0, bob, 0);
        }
        
        // Анимация клевания - наклон вперёд
        if (behavior->state == PECKING) {
            float peck = sin(behavior->peckPhase) * 30.0f;
            glRotatef(peck, 1, 0, 0);
        }
        
        // Цвет в зависимости от состояния
        if (behavior->state == ALERT || behavior->state == TAKING_OFF) {
            glColor3f(0.45f, 0.35f, 0.25f);
        } else {
            glColor3f(render->color.x, render->color.y, render->color.z);
        }
        
        // Переход между состояниями (пульсация)
        if (behavior->stateTransition < 1.0f) {
            float pulse = 1.0f + (1.0f - behavior->stateTransition) * 0.2f;
            glScalef(pulse, pulse, pulse);
        }
        
        // ТЕЛО
        glPushMatrix();
        glScalef(behavior->size, behavior->size * 0.7f, behavior->size * 1.5f);
        glutSolidSphere(1.0f, 8, 6);
        glPopMatrix();
        
        // ГОЛОВА с поворотом
        glPushMatrix();
        glTranslatef(0, behavior->size * 0.3f, behavior->size * 0.8f);
        glRotatef(behavior->headTurnAngle, 0, 1, 0);
        
        if (behavior->state == PECKING) {
            glRotatef(sin(behavior->peckPhase) * 15.0f, 1, 0, 0);
        }
        
        glScalef(behavior->size * 0.6f, behavior->size * 0.6f, behavior->size * 0.6f);
        glutSolidSphere(1.0f, 6, 5);
        
        // КЛЮВ
        glColor3f(0.8f, 0.5f, 0.2f);
        glPushMatrix();
        glTranslatef(0, 0, 1.2f);
        glScalef(0.3f, 0.3f, 0.6f);
        glutSolidCone(0.5, 1.0, 4, 2);
        glPopMatrix();
        
        // ГЛАЗА
        glColor3f(0.05f, 0.05f, 0.05f);
        glPushMatrix();
        glTranslatef(0.4f, 0.2f, 0.6f);
        glutSolidSphere(0.15f, 4, 4);
        glPopMatrix();
        glPushMatrix();
        glTranslatef(-0.4f, 0.2f, 0.6f);
        glutSolidSphere(0.15f, 4, 4);
        glPopMatrix();
        
        glPopMatrix(); // Конец головы
        
        // Восстанавливаем цвет для крыльев
        if (behavior->state == ALERT || behavior->state == TAKING_OFF) {
            glColor3f(0.45f, 0.35f, 0.25f);
        } else {
            glColor3f(render->color.x, render->color.y, render->color.z);
        }
        
        // КРЫЛЬЯ с улучшенной анимацией
        float wingAngle = 0;
        if (behavior->state == SITTING || behavior->state == PECKING || behavior->state == HEAD_TURN) {
            wingAngle = sin(behavior->wingPhase) * 8.0f;
        } else if (behavior->state == WALKING || behavior->state == ALERT) {
            wingAngle = sin(behavior->wingPhase) * 15.0f;
        } else {
            wingAngle = sin(behavior->wingPhase) * 60.0f;
        }
        
        // Левое крыло
        glPushMatrix();
        glTranslatef(-behavior->size * 0.4f, 0, 0);
        glRotatef(20 + wingAngle, 0, 0, 1);
        glScalef(behavior->size * 1.8f, behavior->size * 0.1f, behavior->size * 1.0f);
        glutSolidCube(1.0f);
        glPopMatrix();
        
        // Правое крыло
        glPushMatrix();
        glTranslatef(behavior->size * 0.4f, 0, 0);
        glRotatef(-20 - wingAngle, 0, 0, 1);
        glScalef(behavior->size * 1.8f, behavior->size * 0.1f, behavior->size * 1.0f);
        glutSolidCube(1.0f);
        glPopMatrix();
        
        // ХВОСТ
        glPushMatrix();
        glTranslatef(0, -behavior->size * 0.2f, -behavior->size * 1.0f);
        glRotatef(-30, 1, 0, 0);
        glScalef(behavior->size * 0.8f, behavior->size * 0.1f, behavior->size * 0.8f);
        glutSolidCube(1.0f);
        glPopMatrix();
        
        // НОГИ (только если не летит)
        if (behavior->state != FLYING_AWAY && behavior->state != TAKING_OFF) {
            glColor3f(0.8f, 0.5f, 0.2f);
            
            float legOffset = 0;
            if (behavior->state == WALKING || behavior->state == ALERT) {
                legOffset = sin(behavior->walkTimer) * 0.1f;
            }
            
            // Левая нога
            glPushMatrix();
            glTranslatef(-behavior->size * 0.2f, -behavior->size * 0.5f - legOffset, 0);
            glScalef(behavior->size * 0.1f, behavior->size * 0.4f, behavior->size * 0.1f);
            glutSolidCube(1.0f);
            glPopMatrix();
            
            // Правая нога
            glPushMatrix();
            glTranslatef(behavior->size * 0.2f, -behavior->size * 0.5f + legOffset, 0);
            glScalef(behavior->size * 0.1f, behavior->size * 0.4f, behavior->size * 0.1f);
            glutSolidCube(1.0f);
            glPopMatrix();
        }
        
        glPopMatrix();
    }
    
public:
    BirdRenderSystem(EntityManager& em) : entityManager(em) {}
    
    void render(const Frustum& frustum) const {
        auto birdIDs = entityManager.getAllBirds();
        
        glDisable(GL_LIGHTING);
        
        for (EntityID id : birdIDs) {
            auto* transform = entityManager.getTransform(id);
            if (transform && frustum.sphereInFrustum(transform->position, 5.0f)) {
                renderBird(id);
            }
        }
        
        glEnable(GL_LIGHTING);
    }
};

// ============================================================================
// СНЕЖНАЯ ГОРКА (для сбора снега)
// ============================================================================
struct SnowPile {
    Vec3 position;
    float size;
    int snowAmount;     // Сколько снежков можно собрать
    bool depleted;      // Опустошена?
    float regenTimer;   // Таймер восстановления
    
    SnowPile(const Vec3& pos)
        : position(pos), size(0.8f + (rand() % 50) / 100.0f),
          snowAmount(3 + rand() % 5), depleted(false), regenTimer(0) {}
    
    void update(float dt) {
        if (depleted) {
            regenTimer += dt;
            if (regenTimer > 30.0f) { // Восстанавливается через 30 сек
                snowAmount = 3 + rand() % 5;
                depleted = false;
                regenTimer = 0;
                std::cout << "❄️ Snow pile regenerated" << std::endl;
            }
        }
    }
    
    bool canCollect() const {
        return snowAmount > 0 && !depleted;
    }
    
    void collect() {
        if (snowAmount > 0) {
            snowAmount--;
            if (snowAmount == 0) {
                depleted = true;
                regenTimer = 0;
            }
        }
    }
    
    void render() const {
        if (depleted) return;
        
        glDisable(GL_LIGHTING);
        glEnable(GL_BLEND);
        glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
        
        // Куча снега (куполообразная)
        glColor4f(0.95f, 0.95f, 1.0f, 0.9f);
        
        glPushMatrix();
        glTranslatef(position.x, size * 0.3f, position.z);
        glScalef(size, size * 0.4f, size);
        glutSolidSphere(1.0f, 12, 8);
        glPopMatrix();
        
        // Индикатор количества (маленькие снежки сверху)
        for (int i = 0; i < snowAmount && i < 5; i++) {
            float angle = i * 2 * M_PI / 5;
            float radius = size * 0.4f;
            Vec3 offset(cos(angle) * radius, size * 0.5f, sin(angle) * radius);
            
            glColor4f(1.0f, 1.0f, 1.0f, 0.8f);
            glPushMatrix();
            glTranslatef(position.x + offset.x, offset.y, position.z + offset.z);
            glutSolidSphere(0.1f, 6, 6);
            glPopMatrix();
        }
        
        glDisable(GL_BLEND);
        glEnable(GL_LIGHTING);
    }
};

// ============================================================================
// ЛЕТЯЩИЙ СНЕЖОК
// ============================================================================
struct Snowball {
    Vec3 position;
    Vec3 velocity;
    float lifetime;
    bool active;
    float rotation;
    float rotationSpeed;
    
    Snowball(const Vec3& pos, const Vec3& vel)
        : position(pos), velocity(vel), lifetime(0), active(true),
          rotation(0), rotationSpeed(500.0f + (rand() % 500)) {}
    
    void update(float dt) {
        if (!active) return;
        
        lifetime += dt;
        
        // Гравитация
        velocity.y -= 15.0f * dt;
        
        // Сопротивление воздуха
        velocity.x *= (1.0f - 0.3f * dt);
        velocity.z *= (1.0f - 0.3f * dt);
        
        // Движение
        position += velocity * dt;
        
        // Вращение
        rotation += rotationSpeed * dt;
        
        // Удар о землю
        if (position.y <= 0.1f) {
            active = false;
            std::cout << "💥 Snowball hit ground" << std::endl;
        }
        
        // Слишком старый
        if (lifetime > 5.0f) {
            active = false;
        }
    }
    
    void render() const {
        if (!active) return;
        
        glDisable(GL_LIGHTING);
        glColor3f(1.0f, 1.0f, 1.0f);
        
        glPushMatrix();
        glTranslatef(position.x, position.y, position.z);
        glRotatef(rotation, velocity.x, velocity.y, velocity.z);
        glutSolidSphere(0.15f, 8, 8);
        glPopMatrix();
        
        glEnable(GL_LIGHTING);
    }
    
    bool checkBirdHit(const Vec3& birdPos, float& distance) const {
        if (!active) return false;
        
        distance = (position - birdPos).length();
        
        // ПРЯМОЕ ПОПАДАНИЕ
        if (distance < 0.5f) {
            return true;
        }
        
        return false;
    }
    
    bool checkBirdNearby(const Vec3& birdPos, float& distance) const {
        if (!active) return false;
        
        distance = (position - birdPos).length();
        
        // ПРОЛЕТЕЛ РЯДОМ (пугает)
        if (distance < 2.5f) {
            return true;
        }
        
        return false;
    }
};

// ============================================================================
// МЕНЕДЖЕР СНЕЖКОВ
// ============================================================================
class SnowballManager {
private:
    std::vector<Snowball> snowballs;
    
public:
    void throwSnowball(const Vec3& origin, const Vec3& direction, float power = 15.0f) {
        Vec3 velocity = direction.normalized() * power;
        snowballs.emplace_back(origin, velocity);
        std::cout << "⚾ Snowball thrown! (" << snowballs.size() << " active)" << std::endl;
    }
    
    void update(float dt) {
        for (auto& sb : snowballs) {
            sb.update(dt);
        }
        
        // Удаление неактивных
        size_t before = snowballs.size();
        snowballs.erase(
            std::remove_if(snowballs.begin(), snowballs.end(),
                [](const Snowball& sb) { return !sb.active; }),
            snowballs.end()
        );
        
        if (snowballs.size() < before) {
            // std::cout << "🗑️ Removed " << (before - snowballs.size()) << " snowballs" << std::endl;
        }
    }
    
    void render() const {
        for (const auto& sb : snowballs) {
            sb.render();
        }
    }
    
    int getActiveCount() const {
        return std::count_if(snowballs.begin(), snowballs.end(),
            [](const Snowball& sb) { return sb.active; });
    }
    const std::vector<Snowball>& getSnowballs() const {
    return snowballs;
}
};

// ============================================================================
// AABB для коллизий
// ============================================================================
struct AABB {
    Vec3 min, max;
    
    AABB(const Vec3& center, float width, float height, float depth) {
        min = Vec3(center.x - width/2, center.y, center.z - depth/2);
        max = Vec3(center.x + width/2, center.y + height, center.z + depth/2);
    }
    
    bool intersectsSphere(const Vec3& center, float radius) const {
        float sqDist = 0.0f;
        
        for (int i = 0; i < 3; i++) {
            float v = (i == 0) ? center.x : (i == 1) ? center.y : center.z;
            float minV = (i == 0) ? min.x : (i == 1) ? min.y : min.z;
            float maxV = (i == 0) ? max.x : (i == 1) ? max.y : max.z;
            
            if (v < minV) sqDist += (minV - v) * (minV - v);
            if (v > maxV) sqDist += (v - maxV) * (v - maxV);
        }
        
        return sqDist <= radius * radius;
    }
    
    Vec3 closestPoint(const Vec3& point) const {
        return Vec3(
            std::max(min.x, std::min(point.x, max.x)),
            std::max(min.y, std::min(point.y, max.y)),
            std::max(min.z, std::min(point.z, max.z))
        );
    }
};
// ============================================================================
// Camera
// ============================================================================
class Camera {
private:
    Vec3 position;
    Vec3 forward;
    Vec3 up;
    float yaw, pitch;
    float targetYaw, targetPitch;
    float smoothFactor;

    Frustum frustum;
    
public:
    Camera(const Vec3& pos = {0, 0, 0}) 
        : position(pos), forward(0, 0, -1), up(0, 1, 0), 
          yaw(-90), pitch(0), targetYaw(-90), targetPitch(0),
          smoothFactor(0.3f) {}
    
    // ← ПУБЛИЧНЫЕ ГЕТТЕРЫ/СЕТТЕРЫ:
    void setPosition(const Vec3& pos) { position = pos; }
    Vec3 getPosition() const { return position; }
    Vec3 getForward() const { return forward; }
    Vec3 getRight() const { return forward.cross(up).normalized(); }
    
    void rotate(float deltaYaw, float deltaPitch) {
        // Накапливаем целевые углы
        targetYaw += deltaYaw;
        targetPitch += deltaPitch;
        targetPitch = std::max(-89.0f, std::min(89.0f, targetPitch));
    }
    
    void updateSmooth(float dt) {
        // Плавная интерполяция
        float t = std::min(1.0f, smoothFactor * dt * 60.0f);
        
        yaw += (targetYaw - yaw) * t;
        pitch += (targetPitch - pitch) * t;
        
        // Обновляем forward вектор
        float yawRad = yaw * (float)M_PI / 180.0f;
        float pitchRad = pitch * (float)M_PI / 180.0f;
        
        forward = Vec3(
            cos(yawRad) * cos(pitchRad),
            sin(pitchRad),
            sin(yawRad) * cos(pitchRad)
        ).normalized();
    }
    
    void applyView() const {
        Vec3 center = position + forward;
        gluLookAt(
            position.x, position.y, position.z,
            center.x, center.y, center.z,
            up.x, up.y, up.z
        );
    }

    void updateFrustum(float fov, float aspect, float nearPlane, float farPlane) {
        frustum.updateFrustum(position, forward, up, fov, aspect, nearPlane, farPlane);
    }
    
    const Frustum& getFrustum() const { return frustum; }

    Vec3 getUp() const { return up; }
};

// ← ДОБАВЬ ДЛЯ ОКОН-ЛУЧЕЙ:
    struct WindowLight {
        Vec3 position;
        Vec3 direction; // Направление луча
        bool isOn;
        float brightness;
    };

// ============================================================================
// Здание с анимацией появления
// ============================================================================
struct Building {
    Vec3 position;
    float width, height, depth;
    Vec3 color;
    AABB collider;
    float fadeAlpha;
    float fadeSpeed;
    bool fadingIn;
    
    // ← ДОБАВЬ ДЛЯ LOD:
    LODLevel currentLOD;

    std::vector<WindowLight> windows;
    
    Building(const Vec3& pos, float w, float h, float d, const Vec3& col)
        : position(pos), width(w), height(h), depth(d), color(col),
          collider(pos, w, h, d), fadeAlpha(0.0f), fadeSpeed(1.0f), 
          fadingIn(true), currentLOD(LOD_HIGH) {
        
        // Генерация окон с лучами
        generateWindows();
    }
    
    void generateWindows() {
        // Окна на 4 стенах
        int windowsPerFloor = (int)(width / 2);
        int floors = (int)(height / 3);
        
        for (int floor = 1; floor < floors; floor++) {
            float y = floor * 3.0f;
            
            for (int i = 0; i < windowsPerFloor; i++) {
                float x = -width/2 + 1 + i * 2.0f;
                
                // Передняя стена
                WindowLight wf;
                wf.position = Vec3(position.x + x, y, position.z + depth/2);
                wf.direction = Vec3(0, 0, 1); // Вперёд
                wf.isOn = (rand() % 100) < 70;
                wf.brightness = 0.5f + (rand() % 50) / 100.0f;
                windows.push_back(wf);
                
                // Задняя стена
                WindowLight wb;
                wb.position = Vec3(position.x + x, y, position.z - depth/2);
                wb.direction = Vec3(0, 0, -1); // Назад
                wb.isOn = (rand() % 100) < 70;
                wb.brightness = 0.5f + (rand() % 50) / 100.0f;
                windows.push_back(wb);
            }
        }
    }
    
    void update(float dt) {
        if (fadingIn) {
            fadeAlpha += fadeSpeed * dt;
            if (fadeAlpha >= 1.0f) {
                fadeAlpha = 1.0f;
                fadingIn = false;
            }
        }
        
        // ← ДОБАВЬ: Случайное мерцание окон
        static float flickerTimer = 0;
        flickerTimer += dt;
        if (flickerTimer > 2.0f) {
            for (auto& w : windows) {
                if ((rand() % 100) < 5) { // 5% шанс переключиться
                    w.isOn = !w.isOn;
                }
            }
            flickerTimer = 0;
        }
    }
    
    void updateLOD(float distanceToCamera, const LODSettings& settings) {
        if (distanceToCamera < settings.highDistance) {
            currentLOD = LOD_HIGH;
        } else if (distanceToCamera < settings.mediumDistance) {
            currentLOD = LOD_MEDIUM;
        } else if (distanceToCamera < settings.lowDistance) {
            currentLOD = LOD_LOW;
        } else {
            currentLOD = LOD_CULLED;
        }
    }
    
    void startFadeOut(float speed) {
        fadingIn = false;
        fadeSpeed = -speed;
    }
    
    bool isFullyVisible() const { return fadeAlpha >= 0.99f; }
    bool isFullyInvisible() const { return fadeAlpha <= 0.01f; }
};

// ============================================================================
// Простые тени (круглые пятна)
// ============================================================================
class SimpleShadowSystem {
public:
    static void renderBlobShadow(const Vec3& objectPos, float radius, float alpha = 0.3f) {
        glDisable(GL_LIGHTING);
        glEnable(GL_BLEND);
        glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
        glDepthMask(GL_FALSE);
        
        glColor4f(0.0f, 0.0f, 0.0f, alpha);
        
        glPushMatrix();
        glTranslatef(objectPos.x, 0.02f, objectPos.z); // Чуть выше земли
        glRotatef(90, 1, 0, 0);
        
        // Рисуем круг
        glBegin(GL_TRIANGLE_FAN);
        glVertex3f(0, 0, 0);
        for (int i = 0; i <= 16; i++) {
            float angle = i * 2 * M_PI / 16;
            glVertex3f(cos(angle) * radius, sin(angle) * radius, 0);
        }
        glEnd();
        
        glPopMatrix();
        
        glDepthMask(GL_TRUE);
        glDisable(GL_BLEND);
        glEnable(GL_LIGHTING);
    }
    
    static void renderBuildingShadow(const Building& b, const Vec3& lightDir) {
        // Направление тени (противоположно свету)
        Vec3 shadowDir = lightDir * -1.0f;
        shadowDir.y = -abs(shadowDir.y); // Всегда вниз
        shadowDir = shadowDir.normalized();
        
        float shadowLength = b.height * 1.5f; // Длина тени зависит от высоты
        
        glDisable(GL_LIGHTING);
        glEnable(GL_BLEND);
        glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
        glDepthMask(GL_FALSE);
        
        glColor4f(0.0f, 0.0f, 0.0f, 0.25f * b.fadeAlpha);
        
        // Основание здания
        float hw = b.width / 2;
        float hd = b.depth / 2;
        
        Vec3 corners[4] = {
            Vec3(b.position.x - hw, 0, b.position.z - hd),
            Vec3(b.position.x + hw, 0, b.position.z - hd),
            Vec3(b.position.x + hw, 0, b.position.z + hd),
            Vec3(b.position.x - hw, 0, b.position.z + hd)
        };
        
        // Смещение для тени
        Vec3 offset = Vec3(shadowDir.x, 0, shadowDir.z) * shadowLength;
        
        glBegin(GL_QUADS);
        for (int i = 0; i < 4; i++) {
            Vec3 base = corners[i];
            Vec3 tip = corners[i] + offset;
            
            glColor4f(0.0f, 0.0f, 0.0f, 0.25f * b.fadeAlpha);
            glVertex3f(base.x, 0.01f, base.z);
            
            glColor4f(0.0f, 0.0f, 0.0f, 0.0f); // Затухает к краю
            glVertex3f(tip.x, 0.01f, tip.z);
            
            int next = (i + 1) % 4;
            Vec3 nextTip = corners[next] + offset;
            
            glColor4f(0.0f, 0.0f, 0.0f, 0.0f);
            glVertex3f(nextTip.x, 0.01f, nextTip.z);
            
            glColor4f(0.0f, 0.0f, 0.0f, 0.25f * b.fadeAlpha);
            glVertex3f(corners[next].x, 0.01f, corners[next].z);
        }
        glEnd();
        
        glDepthMask(GL_TRUE);
        glDisable(GL_BLEND);
        glEnable(GL_LIGHTING);
    }
};

// ============================================================================
// Чанк с биомами
// ============================================================================
class Chunk {
private:
    ChunkCoord coord;
    std::vector<Building> buildings;
    std::vector<Tree> trees;
    bool generated;
    float lifeTime;
    BiomeType biome;
    std::vector<SnowPile> snowPiles;
    EntityManager* entityManagerPtr;
    
public:
    Chunk(const ChunkCoord& c) 
        : coord(c), generated(false), lifeTime(0.0f), biome(CITY_CENTER), entityManagerPtr(nullptr) {}

    void cleanupBirds() {
    if (entityManagerPtr) {
        for (EntityID birdID : birdEntities) {
            entityManagerPtr->destroyEntity(birdID);
        }
        birdEntities.clear();
    }
}

    void generate(const GameConfig& config, const VoronoiBiomeManager& biomeManager, EntityManager& entityManager) {
    if (generated) return;
    entityManagerPtr = &entityManager; // ← ДОБАВЬ ЭТУ СТРОКУ
    
    // VORONOI: используем seed БЛИЖАЙШЕГО города!
    Vec3 chunkCenter(
        coord.x * config.world.chunkSize + config.world.chunkSize / 2.0f,
        0,
        coord.z * config.world.chunkSize + config.world.chunkSize / 2.0f
    );
    
    unsigned int citySeed = biomeManager.getCitySeedAt(chunkCenter);
    unsigned int seed = citySeed + coord.x * 73856093 + coord.z * 19349663;
    std::mt19937 rng(seed);
    
    float chunkWorldX = coord.x * config.world.chunkSize;
    float chunkWorldZ = coord.z * config.world.chunkSize;
    
    biome = biomeManager.getBiomeAtChunk(coord, config.world.chunkSize);
    
    std::uniform_real_distribution<float> posDist(0, (float)config.world.chunkSize);
    
    // Генерация по биому
    switch(biome) {
        case CITY_CENTER:
            generateBuildings(rng, posDist, chunkWorldX, chunkWorldZ, config, 6);
            break;
            
        case CITY_OUTSKIRTS:
            generateBuildings(rng, posDist, chunkWorldX, chunkWorldZ, config, 2);
            generateTrees(rng, posDist, chunkWorldX, chunkWorldZ, 2);
            break;
            
        case TRANSITION:
            generateBuildings(rng, posDist, chunkWorldX, chunkWorldZ, config, 1);
            generateTrees(rng, posDist, chunkWorldX, chunkWorldZ, 5);
            break;
            
        case FOREST_EDGE:
            generateTrees(rng, posDist, chunkWorldX, chunkWorldZ, 8);
            break;
            
        case DEEP_FOREST:
            generateTrees(rng, posDist, chunkWorldX, chunkWorldZ, 15);
            break;
    }

    generateBirds(rng, posDist, chunkWorldX, chunkWorldZ, config, entityManager);

    generateSnowPiles(rng, posDist, chunkWorldX, chunkWorldZ);

    generated = true;
}
    
private:

void renderWindows(const Building& b, const Frustum& frustum, const Vec3& cameraPos) const {
    glDisable(GL_LIGHTING);
    
    // ========================================
    // ПРОХОД 1: Окна С depth test
    // ========================================
    glEnable(GL_DEPTH_TEST);  // ← УБЕДИМСЯ что включён
    
    for (const auto& w : b.windows) {
        if (!w.isOn) continue;
        
        // Окно (светящийся квадрат)
        glColor4f(1.0f, 0.9f, 0.6f, b.fadeAlpha * 0.9f);
        
        glPushMatrix();
        glTranslatef(w.position.x, w.position.y, w.position.z);
        
        // Поворот окна по направлению
        if (w.direction.z > 0.5f || w.direction.z < -0.5f) {
            glScalef(0.5f, 1.0f, 0.01f);
        } else {
            glRotatef(90, 0, 1, 0);
            glScalef(0.5f, 1.0f, 0.01f);
        }
        glutSolidCube(1.0);
        glPopMatrix();
    }
    
    // ← Только для лучей!
    
    for (const auto& w : b.windows) {
        if (!w.isOn) continue;
        renderLightBeam(w, b.fadeAlpha, cameraPos);
    }
       // ← Включаем обратно
    glEnable(GL_LIGHTING);
}

void renderLightBeam(const WindowLight& w, float alpha, const Vec3& cameraPos) const {
    if (alpha < 0.3f) return;
    
    // Луч только если камера не слишком далеко
    float distToCamera = (w.position - cameraPos).length();
    if (distToCamera > 50.0f) return;
    
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE);
    glDepthMask(GL_FALSE);
    
    // Размеры окна
    float windowWidth = 0.5f;
    float windowHeight = 1.0f;
    
    // ========================================
    // НАПРАВЛЕНИЕ ЛУЧА: вперёд + вниз (45°)
    // ========================================
    Vec3 forwardDir = w.direction;           // Направление от стены
    Vec3 downDir(0, -1, 0);                  // Вниз
    
    // Смешиваем: 60% вперёд + 40% вниз = угол ~50°
    Vec3 beamDir = (forwardDir * 0.7f + downDir * 0.5f).normalized();
    
    // Определяем right вектор (перпендикулярно стене)
    Vec3 right;
    if (abs(w.direction.z) > 0.5f) {
        right = Vec3(1, 0, 0);
    } else {
        right = Vec3(0, 0, 1);
    }
    
    // ========================================
    // ВЕЕР ЛУЧЕЙ (5 штук от центра окна)
    // ========================================
    int numBeams = 5;
    float beamSpread = 0.8f; // Ширина веера
    
    for (int i = 0; i < numBeams; i++) {
        float t = (float)i / (numBeams - 1) - 0.5f; // -0.5 до 0.5
        
        // Начальная точка луча (по ширине окна)
        Vec3 startOffset = right * (t * windowWidth * beamSpread);
        Vec3 startPos = w.position + startOffset;
        
        // Направление луча (с небольшим отклонением для веера)
        Vec3 rayDir = beamDir + right * (t * 0.3f); // Веер расходится
        rayDir = rayDir.normalized();
        
        float beamLength = 4.0f + w.brightness * 2.0f;
        int segments = 8;
        float baseWidth = 0.06f;
        
        glBegin(GL_QUAD_STRIP);
        for (int j = 0; j <= segments; j++) {
            float s = (float)j / segments;
            Vec3 pos = startPos + rayDir * (beamLength * s);
            
            float width = baseWidth * (1.0f + s * 1.5f); // Расширяется
            float brightness = w.brightness * (1.0f - s * 0.85f) * alpha;
            
            // Перпендикуляр для толщины луча
            Vec3 perpendicular = rayDir.cross(Vec3(0, 1, 0));
            if (perpendicular.length() < 0.1f) {
                perpendicular = rayDir.cross(Vec3(1, 0, 0));
            }
            perpendicular = perpendicular.normalized();
            
            Vec3 p1 = pos + perpendicular * width;
            Vec3 p2 = pos - perpendicular * width;
            
            glColor4f(1.0f, 0.9f, 0.6f, brightness * 0.5f);
            glVertex3f(p1.x, p1.y, p1.z);
            glVertex3f(p2.x, p2.y, p2.z);
        }
        glEnd();
    }
    
    // ========================================
    // ОБЪЁМНЫЙ КОНУС (мягкое свечение)
    // ========================================
    float coneLength = 5.0f;
    int coneSegments = 6;
    
    glBegin(GL_QUAD_STRIP);
    for (int i = 0; i <= coneSegments; i++) {
        float s = (float)i / coneSegments;
        Vec3 pos = w.position + beamDir * (coneLength * s);
        
        float coneWidth = 0.4f * (1.0f + s * 3.0f); // Сильно расширяется
        float brightness = w.brightness * (1.0f - s * 0.95f) * alpha;
        
        Vec3 p1 = pos + right * coneWidth;
        Vec3 p2 = pos - right * coneWidth;
        
        glColor4f(1.0f, 0.85f, 0.5f, brightness * 0.15f); // Мягкое свечение
        glVertex3f(p1.x, p1.y, p1.z);
        glVertex3f(p2.x, p2.y, p2.z);
    }
    glEnd();
    
    glDepthMask(GL_TRUE);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
}

// ← ДОБАВЬ МЕТОД:
    void generateSnowPiles(std::mt19937& rng,
                          std::uniform_real_distribution<float>& posDist,
                          float chunkWorldX, float chunkWorldZ) {
        
        // Только в городских биомах и переходной зоне
        int pileCount = 0;
        if (biome == CITY_CENTER) pileCount = 2;
        else if (biome == CITY_OUTSKIRTS) pileCount = 3;
        else if (biome == TRANSITION) pileCount = 4;
        else return; // В лесу нет горок
        
        for (int i = 0; i < pileCount; i++) {
            Vec3 pilePos(
                chunkWorldX + posDist(rng),
                0,
                chunkWorldZ + posDist(rng)
            );
            
            // Проверка что не в здании
            bool insideBuilding = false;
            for (const auto& b : buildings) {
                if (pilePos.x > b.position.x - b.width/2 && 
                    pilePos.x < b.position.x + b.width/2 &&
                    pilePos.z > b.position.z - b.depth/2 && 
                    pilePos.z < b.position.z + b.depth/2) {
                    insideBuilding = true;
                    break;
                }
            }
            
            if (!insideBuilding) {
                snowPiles.emplace_back(pilePos);
            }
        }
    }

    void generateBuildings(std::mt19937& rng, 
                          std::uniform_real_distribution<float>& posDist,
                          float chunkWorldX, float chunkWorldZ,
                          const GameConfig& config, int count) {
        
        std::uniform_real_distribution<float> heightDist(config.building.minHeight, config.building.maxHeight);
        std::uniform_real_distribution<float> sizeDist(config.building.minSize, config.building.maxSize);
        std::uniform_real_distribution<float> colorDist(0.3f, 0.5f);
        
        for (int i = 0; i < count; ++i) {
            Vec3 pos(
                chunkWorldX + posDist(rng),
                0,
                chunkWorldZ + posDist(rng)
            );
            
            float distToSpawn = std::sqrt(pos.x * pos.x + pos.z * pos.z);
            if (distToSpawn < config.world.spawnSafeZone) continue;
            
            float w = sizeDist(rng);
            float h = heightDist(rng);
            float d = sizeDist(rng);
            Vec3 col(colorDist(rng), colorDist(rng), colorDist(rng) + 0.1f);
            
            buildings.emplace_back(pos, w, h, d, col);
            buildings.back().fadeSpeed = 1.0f / config.world.fadeInTime;
        }
    }
    
    void generateTrees(std::mt19937& rng,
                      std::uniform_real_distribution<float>& posDist,
                      float chunkWorldX, float chunkWorldZ, int count) {
        
        std::uniform_real_distribution<float> heightDist(8.0f, 15.0f);
        std::uniform_int_distribution<int> typeDist(0, 2);
        
        for (int i = 0; i < count; ++i) {
            Vec3 pos(
                chunkWorldX + posDist(rng),
                0,
                chunkWorldZ + posDist(rng)
            );
            
            // Минимальное расстояние между деревьями
            bool tooClose = false;
            for (const auto& tree : trees) {
                if ((pos - tree.position).length() < 3.0f) {
                    tooClose = true;
                    break;
                }
            }
            if (tooClose) continue;
            
            TreeType type = static_cast<TreeType>(typeDist(rng));
            float height = heightDist(rng);
            
            if (biome == DEEP_FOREST) {
                height *= 1.3f; // Выше в глубоком лесу
            }
            
            trees.emplace_back(pos, type, height);
        }
    }

    std::vector<EntityID> birdEntities; // ECS птицы
    
    void generateBirds(std::mt19937& rng,
                  std::uniform_real_distribution<float>& posDist,
                  float chunkWorldX, float chunkWorldZ,
                  const GameConfig& config,
                  EntityManager& entityManager) { // ← ДОБАВИЛИ ПАРАМЕТР
    
    // Птицы только в городских биомах
    if (biome == DEEP_FOREST || biome == FOREST_EDGE) return;
    
    int groundBirds = 0;
    int roofBirds = 0;
    
    if (biome == CITY_CENTER) {
        groundBirds = 4;
        roofBirds = 3;
    } else if (biome == CITY_OUTSKIRTS) {
        groundBirds = 3;
        roofBirds = 2;
    } else if (biome == TRANSITION) {
        groundBirds = 2;
        roofBirds = 1;
    }
    
    // ПТИЦЫ НА ЗЕМЛЕ
    for (int i = 0; i < groundBirds; ++i) {
        Vec3 groundPos(
            chunkWorldX + posDist(rng),
            0.0f,
            chunkWorldZ + posDist(rng)
        );
        
        // Проверка что не в здании
        bool insideBuilding = false;
        for (const auto& b : buildings) {
            if (groundPos.x > b.position.x - b.width/2 && 
                groundPos.x < b.position.x + b.width/2 &&
                groundPos.z > b.position.z - b.depth/2 && 
                groundPos.z < b.position.z + b.depth/2) {
                insideBuilding = true;
                break;
            }
        }
        
        if (!insideBuilding) {
            // СОЗДАЁМ ECS СУЩНОСТЬ
            EntityID birdID = entityManager.createEntity();
            
            // Transform
            TransformComponent transform(groundPos);
            entityManager.addTransform(birdID, transform);
            
            // Physics
            PhysicsComponent physics(0.05f); // Лёгкая масса
            physics.onGround = true;
            entityManager.addPhysics(birdID, physics);
            
            // Behavior
            BirdBehaviorComponent behavior;
            behavior.location = ON_GROUND;
            behavior.size = 0.25f + (rand() % 15) / 100.0f;
            behavior.walkSpeed = 1.0f + (rand() % 50) / 100.0f;
            
            // Случайное начальное направление
            float angle = (rand() % 628) / 100.0f;
            behavior.currentDirection = Vec3(cos(angle), 0, sin(angle));
            behavior.targetDirection = behavior.currentDirection;
            
            // Начальное состояние
            if (rand() % 2 == 0) {
                behavior.state = WALKING;
                // pickNewWalkTarget будет вызван системой
            } else {
                behavior.state = PECKING;
            }
            
            entityManager.addBirdBehavior(birdID, behavior);
            
            // Render
            RenderComponent render;
            render.color = Vec3(0.3f, 0.28f, 0.26f);
            entityManager.addRender(birdID, render);
            
            birdEntities.push_back(birdID);
        }
    }
    
    // ПТИЦЫ НА КРЫШАХ
    if (!buildings.empty()) {
        std::uniform_int_distribution<int> buildingDist(0, buildings.size() - 1);
        std::uniform_int_distribution<int> locationDist(0, 1);
        std::uniform_int_distribution<int> sideDist(0, 3);
        
        for (int i = 0; i < roofBirds; ++i) {
            const Building& building = buildings[buildingDist(rng)];
            
            BirdLocation location = (locationDist(rng) == 0) ? ON_ROOF_CENTER : ON_ROOF_EDGE;
            
            Vec3 roofPos;
            if (location == ON_ROOF_EDGE) {
                int side = sideDist(rng);
                switch(side) {
                    case 0: roofPos = Vec3(building.position.x + building.width/2, building.position.y + building.height, building.position.z); break;
                    //                                                             ^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^ ЗАМЕНИ ТУТ
                    case 1: roofPos = Vec3(building.position.x - building.width/2, building.position.y + building.height, building.position.z); break;
                    //                                                             ^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^ И ТУТ
                    case 2: roofPos = Vec3(building.position.x, building.position.y + building.height, building.position.z + building.depth/2); break;
                    //                                          ^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^ И ТУТ
                    case 3: roofPos = Vec3(building.position.x, building.position.y + building.height, building.position.z - building.depth/2); break;
                    //                                          ^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^^ И ТУТ
                }
            } else {
                roofPos = Vec3(
                    building.position.x + (posDist(rng) - config.world.chunkSize/2) * 0.2f,
                    building.position.y + building.height,
                    building.position.z + (posDist(rng) - config.world.chunkSize/2) * 0.2f
                );
            }
            
            Vec3 bounds(building.width * 0.4f, 0, building.depth * 0.4f);
            
            // СОЗДАЁМ ECS СУЩНОСТЬ
            EntityID birdID = entityManager.createEntity();
            
            TransformComponent transform(roofPos);
            entityManager.addTransform(birdID, transform);
            
            PhysicsComponent physics(0.05f);
            physics.onGround = false;
            entityManager.addPhysics(birdID, physics);
            
            BirdBehaviorComponent behavior;
            behavior.location = location;
            behavior.size = 0.25f + (rand() % 15) / 100.0f;
            behavior.walkSpeed = 1.0f + (rand() % 50) / 100.0f;
            behavior.buildingBounds = bounds;
            behavior.buildingCenter = Vec3(building.position.x, building.position.y + building.height, building.position.z);
            behavior.state = SITTING;
            
            float angle = (rand() % 628) / 100.0f;
            behavior.currentDirection = Vec3(cos(angle), 0, sin(angle));
            behavior.targetDirection = behavior.currentDirection;
            
            entityManager.addBirdBehavior(birdID, behavior);
            
            RenderComponent render;
            render.color = Vec3(0.3f, 0.28f, 0.26f);
            entityManager.addRender(birdID, render);
            
            birdEntities.push_back(birdID);
        }
    }
}

public:

void update(float dt, const Vec3& playerPos, const Vec3& playerForward) {
    lifeTime += dt;
    
    // Обновление зданий
    for (auto& b : buildings) {
        b.update(dt);
    }

    // ← ДОБАВЬ:
        for (auto& pile : snowPiles) {
            pile.update(dt);
        }
}
    
    void startFadeOut(float fadeTime) {
        for (auto& b : buildings) {
            b.startFadeOut(1.0f / fadeTime);
        }
    }
    
    bool canBeUnloaded() const {
    // Можно выгрузить только если далеко от игрока
    // (проверка расстояния делается в InfiniteWorld)
    
    // Если есть здания, проверяем что все исчезли
    for (const auto& b : buildings) {
        if (!b.isFullyInvisible()) return false;
    }
    
    // Деревья не исчезают, но чанк можно выгрузить если он далеко
    return true;
}

    void render(const Frustum& frustum, const Vec3& cameraPos, const LODSettings& lodSettings) const {
    Vec3 lightDir(0.3f, -1.0f, 0.5f); // Направление света
    lightDir = lightDir.normalized();
    // ✅ ДОБАВЬ ЭТИ КОНСТАНТЫ в начало метода:
const float HORIZONTAL_MARGIN = 3.0f;  // Запас по X, Z
const float VERTICAL_MARGIN = 5.0f;
    
    // Тени от зданий
    for (auto& b : buildings) {
        if (b.fadeAlpha > 0.1f) {
            SimpleShadowSystem::renderBuildingShadow(b, lightDir);
        }
    }
    
    // Тени от деревьев (круглые blob shadows)
    for (const auto& tree : trees) {
        if (frustum.sphereInFrustum(tree.position, tree.height)) {
            SimpleShadowSystem::renderBlobShadow(tree.position, tree.trunkRadius * 3.0f, 0.4f);
        }
    }

    glEnable(GL_LIGHTING);
    glEnable(GL_LIGHT0);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    
    int renderedBuildings = 0;
    int culledBuildings = 0;
    
    for (auto& b : buildings) {
        if (b.fadeAlpha <= 0.01f) continue;
        
        // ← FRUSTUM CULLING:
        // СТАЛО:
Vec3 bmin(b.position.x - b.width/2 - HORIZONTAL_MARGIN, 
          -VERTICAL_MARGIN, 
          b.position.z - b.depth/2 - HORIZONTAL_MARGIN);
Vec3 bmax(b.position.x + b.width/2 + HORIZONTAL_MARGIN, 
          b.height + VERTICAL_MARGIN, 
          b.position.z + b.depth/2 + HORIZONTAL_MARGIN);
        
        if (!frustum.boxInFrustum(bmin, bmax)) {
            culledBuildings++;
            continue; // Не видно - не рендерим
        }
        
        // ← LOD РАСЧЁТ:
        float dist = (b.position - cameraPos).length();
        Building& building = const_cast<Building&>(b); // Hack для const метода
        building.updateLOD(dist, lodSettings);
        
        if (building.currentLOD == LOD_CULLED) {
            culledBuildings++;
            continue;
        }
        
        renderedBuildings++;
        
        // РЕНДЕР ЗДАНИЯ
        glPushMatrix();
        glTranslatef(b.position.x, b.height / 2, b.position.z);
        
        GLfloat mat_diffuse[] = {b.color.x, b.color.y, b.color.z, b.fadeAlpha};
        GLfloat mat_ambient[] = {b.color.x * 0.5f, b.color.y * 0.5f, b.color.z * 0.5f, b.fadeAlpha};
        glMaterialfv(GL_FRONT_AND_BACK, GL_DIFFUSE, mat_diffuse);
        glMaterialfv(GL_FRONT_AND_BACK, GL_AMBIENT, mat_ambient);
        
        if (b.fadeAlpha < 0.99f) {
            glDepthMask(GL_FALSE);
        }
        
                // ← LOD ДЕТАЛИЗАЦИЯ:
        glScalef(b.width, b.height, b.depth);

        // ВСЕГДА рендерим куб здания
        glutSolidCube(1.0);

        if (b.fadeAlpha < 0.99f) {
            glDepthMask(GL_TRUE);
        }

        glPopMatrix();

    }
    
    glDisable(GL_BLEND);
    
    // Рендер деревьев с frustum culling
    for (const auto& tree : trees) {
        if (frustum.sphereInFrustum(tree.position, tree.height)) {
            tree.render();
        }
    }

    // Снежные горки
        for (const auto& pile : snowPiles) {
            if (frustum.sphereInFrustum(pile.position, pile.size)) {
                pile.render();
            }
        }

    glEnable(GL_LIGHTING);
    
    // DEBUG (можно убрать):
    // std::cout << "Rendered: " << renderedBuildings << " Culled: " << culledBuildings << std::endl;
}
    // ← ДОБАВЬ МЕТОД:
    SnowPile* findNearbySnowPile(const Vec3& pos, float radius = 2.0f) {
        for (auto& pile : snowPiles) {
            if ((pile.position - pos).length() < radius) {
                return &pile;
            }
        }
        return nullptr;
    }
    
    // ← ДОБАВЬ МЕТОД:
    std::vector<EntityID>& getBirdEntities() { return birdEntities; }

    void renderWindowsOnly(const Frustum& frustum, const Vec3& cameraPos, const LODSettings& lodSettings) const {
    for (auto& b : buildings) {
        if (b.fadeAlpha <= 0.5f) continue;
        
        // ✅ ФИКС: Добавляем frustum culling для ЗДАНИЯ!
        Vec3 bmin(b.position.x - b.width/2, 0, b.position.z - b.depth/2);
        Vec3 bmax(b.position.x + b.width/2, b.height, b.position.z + b.depth/2);
        
        if (!frustum.boxInFrustum(bmin, bmax)) {
            continue; // ✅ Здание не видно - окна тоже не рендерим!
        }
        
        float dist = (b.position - cameraPos).length();
        Building& building = const_cast<Building&>(b);
        building.updateLOD(dist, lodSettings);
        
        if (building.currentLOD == LOD_HIGH || building.currentLOD == LOD_MEDIUM) {
            renderWindows(b, frustum, cameraPos);
        }
    }
}
    
    bool checkCollision(const Vec3& pos, float radius, Vec3& correction) const {
        bool collided = false;
        correction = Vec3(0, 0, 0);
        
        // Коллизии с деревьями
        for (const auto& tree : trees) {
            float distXZ = std::sqrt(
                (pos.x - tree.position.x) * (pos.x - tree.position.x) +
                (pos.z - tree.position.z) * (pos.z - tree.position.z)
            );
            
            if (distXZ < tree.trunkRadius + radius) {
                Vec3 diff(pos.x - tree.position.x, 0, pos.z - tree.position.z);
                float dist = diff.length();
                if (dist > 0.001f) {
                    Vec3 pushOut = diff.normalized() * (tree.trunkRadius + radius - dist);
                    correction += pushOut;
                    collided = true;
                }
            }
        }
        
        // Коллизии со зданиями
        for (const auto& b : buildings) {
            if (b.fadeAlpha < 0.5f) continue;
            
            if (b.collider.intersectsSphere(pos, radius)) {
                Vec3 closest = b.collider.closestPoint(pos);
                Vec3 diff = pos - closest;
                float dist = diff.length();
                
                if (dist < radius && dist > 0.001f) {
                    Vec3 pushOut = diff.normalized() * (radius - dist);
                    correction += pushOut;
                    collided = true;
                }
            }
        }
        
        return collided;
    }
    
    float getLifeTime() const { return lifeTime; }
    ChunkCoord getCoord() const { return coord; }
    BiomeType getBiome() const { return biome; }
};

class InfiniteWorld {
private:
    std::unordered_map<ChunkCoord, std::unique_ptr<Chunk>> activeChunks;
    const GameConfig& config;
    ChunkCoord lastPlayerChunk;
    VoronoiBiomeManager biomeManager; // ДОБАВЬ!

    EntityManager entityManager;            // ← ECS Manager
BirdUpdateSystem birdUpdateSystem;      // ← Система обновления
BirdRenderSystem birdRenderSystem;      // ← Система рендеринга
    ChunkCoord worldToChunk(const Vec3& worldPos) const {
        return {
            (int)std::floor(worldPos.x / config.world.chunkSize),
            (int)std::floor(worldPos.z / config.world.chunkSize)
        };
    }
    
    float chunkDistance(const ChunkCoord& a, const ChunkCoord& b) const {
        int dx = a.x - b.x;
        int dz = a.z - b.z;
        return std::sqrt((float)(dx*dx + dz*dz));
    }
    
    void unloadOldChunks() {
        if (activeChunks.size() <= config.world.maxCachedChunks) return;
        
        std::vector<ChunkCoord> toRemove;
        
        for (auto& [coord, chunk] : activeChunks) {
            if (chunkDistance(coord, lastPlayerChunk) > config.world.renderDistance + 2) {
                toRemove.push_back(coord);
            }
        }
        
        for (const auto& coord : toRemove) {
            auto it = activeChunks.find(coord);
            if (it != activeChunks.end()) {
                it->second->startFadeOut(config.world.fadeOutTime);
            }
        }
    }
    
public:

    InfiniteWorld(const GameConfig& cfg) 
    : config(cfg), lastPlayerChunk{0, 0}, 
      biomeManager(cfg.world.worldSeed),
      birdUpdateSystem(entityManager),
      birdRenderSystem(entityManager) {}
    
    void updatePlayerPosition(const Vec3& playerPos) {
        ChunkCoord playerChunk = worldToChunk(playerPos);
        
        for (int x = -config.world.renderDistance; x <= config.world.renderDistance; ++x) {
            for (int z = -config.world.renderDistance; z <= config.world.renderDistance; ++z) {
                ChunkCoord coord{playerChunk.x + x, playerChunk.z + z};
                
                if (activeChunks.find(coord) == activeChunks.end()) {
                    auto chunk = std::make_unique<Chunk>(coord);
                    chunk->generate(config, biomeManager, entityManager); // Передаём biomeManager!
                    activeChunks[coord] = std::move(chunk);
                }
            }
        }
        
        lastPlayerChunk = playerChunk;
        unloadOldChunks();
    }
    
    void update(float dt, const Vec3& playerPos, const Vec3& playerForward) {
    // ОБНОВЛЕНИЕ ПТИЦ ЧЕРЕЗ ECS
    birdUpdateSystem.update(dt, playerPos, playerForward);
    
    std::vector<ChunkCoord> toErase;
    
    for (auto& [coord, chunk] : activeChunks) {
        chunk->update(dt, playerPos, playerForward);
        
        float distance = chunkDistance(coord, lastPlayerChunk);
        
        // ЖЁСТКОЕ УДАЛЕНИЕ далёких чанков (даже с деревьями)
        if (distance > config.world.renderDistance + 3) {
            toErase.push_back(coord);
        }
        // Мягкое удаление для чанков со зданиями
        else if (distance > config.world.renderDistance + 2 && chunk->canBeUnloaded()) {
            toErase.push_back(coord);
        }
    }
    
    for (const auto& coord : toErase) {
    auto it = activeChunks.find(coord);
    if (it != activeChunks.end()) {
        it->second->cleanupBirds(); // ← ДОБАВЬ ЭТОТ БЛОК
    }
    activeChunks.erase(coord);
    }
    
    // Очистка далёких городов
    static float cleanupTimer = 0;
    cleanupTimer += dt;
    if (cleanupTimer > 30.0f) {
        Vec3 playerPos(lastPlayerChunk.x * config.world.chunkSize, 0,
                      lastPlayerChunk.z * config.world.chunkSize);
        biomeManager.cleanDistantCache(playerPos);
        cleanupTimer = 0;
        
        // DEBUG: показываем количество чанков
        std::cout << "🗑️ Active chunks: " << activeChunks.size() << std::endl;
    }
}
    
    void render(const Frustum& frustum, const Vec3& cameraPos, const LODSettings& lodSettings) const {
    for (const auto& [coord, chunk] : activeChunks) {
        chunk->render(frustum, cameraPos, lodSettings);
    }
    
    // РЕНДЕРИНГ ПТИЦ ЧЕРЕЗ ECS
    birdRenderSystem.render(frustum);
}

    // ← ДОБАВЬ
    void renderWindowsOnly(const Frustum& frustum, const Vec3& cameraPos, const LODSettings& lodSettings) const {
        for (const auto& [coord, chunk] : activeChunks) {
            chunk->renderWindowsOnly(frustum, cameraPos, lodSettings);
        }
    }

    bool checkCollision(const Vec3& pos, float radius, Vec3& correction) const {
        ChunkCoord playerChunk = worldToChunk(pos);
        bool collided = false;
        correction = Vec3(0, 0, 0);
        
        for (int x = -1; x <= 1; ++x) {
            for (int z = -1; z <= 1; ++z) {
                ChunkCoord coord{playerChunk.x + x, playerChunk.z + z};
                auto it = activeChunks.find(coord);
                if (it != activeChunks.end()) {
                    Vec3 chunkCorrection;
                    if (it->second->checkCollision(pos, radius, chunkCorrection)) {
                        correction += chunkCorrection;
                        collided = true;
                    }
                }
            }
        }
        
        return collided;
    }
    
    // ← ДОБАВЬ:
    SnowPile* findNearbySnowPile(const Vec3& pos, float radius = 2.0f) {
        ChunkCoord playerChunk = worldToChunk(pos);
        
        for (int x = -1; x <= 1; ++x) {
            for (int z = -1; z <= 1; ++z) {
                ChunkCoord coord{playerChunk.x + x, playerChunk.z + z};
                auto it = activeChunks.find(coord);
                if (it != activeChunks.end()) {
                    SnowPile* pile = it->second->findNearbySnowPile(pos, radius);
                    if (pile) return pile;
                }
            }
        }
        return nullptr;
    }

    void checkSnowballBirdInteractions(SnowballManager& snowballMgr) {
    for (auto& [coord, chunk] : activeChunks) {
        auto& birdIDs = chunk->getBirdEntities();
        
        for (EntityID birdID : birdIDs) {
            auto* transform = entityManager.getTransform(birdID);
            if (!transform) continue;
            
            // Проверяем каждый снежок
            for (const auto& sb : snowballMgr.getSnowballs()) {
                if (!sb.active) continue;
                
                float dist;
                if (sb.checkBirdHit(transform->position, dist)) {
                    birdUpdateSystem.hitBySnowball(birdID);
                } else if (sb.checkBirdNearby(transform->position, dist)) {
                    birdUpdateSystem.scareBySnowball(birdID, sb.position);
                }
            }
        }
    }
}

    // ДОБАВЬ: для динамического тумана
    BiomeType getCurrentBiome(const Vec3& pos) const {
        return biomeManager.getBiomeAt(pos);
    }
    
    int getActiveChunkCount() const { return activeChunks.size(); }
};

// ============================================================================
// Снег (упрощённая версия)
// ============================================================================
// ============================================================================
// Снег с поддержкой погоды
// ============================================================================
struct Snowflake {
    Vec3 position;
    Vec3 velocity;
    float phase;
};

class SnowSystem : public IComponent {
private:
    std::vector<Snowflake> particles;
    const GameConfig::SnowConfig& config;
    const WeatherSystem* weather;
    std::mt19937 rng;
    Vec3 playerPos;
    
    float randomFloat(float min, float max) {
        std::uniform_real_distribution<float> dist(min, max);
        return dist(rng);
    }
    
    void respawnParticle(Snowflake& flake) {
        float angle = randomFloat(0, 2 * (float)M_PI);
        float radius = randomFloat(0, config.spawnRadius);
        
        flake.position = Vec3(
            playerPos.x + radius * cos(angle),
            playerPos.y + randomFloat(10, 20),
            playerPos.z + radius * sin(angle)
        );
        flake.velocity = Vec3(0, -config.fallSpeed, 0);
        flake.phase = randomFloat(0, 2 * (float)M_PI);
    }
    
public:
    SnowSystem(const GameConfig::SnowConfig& cfg) 
        : config(cfg), weather(nullptr), rng(std::random_device{}()), playerPos(0, 0, 0) {
        particles.resize(config.particleCount);
        for (auto& p : particles) respawnParticle(p);
    }
    
    void setWeather(const WeatherSystem* w) { weather = w; }
    void setPlayerPosition(const Vec3& pos) { playerPos = pos; }
    
    void update(float dt) override {
    for (auto& flake : particles) {
        flake.phase += dt;
        
        // ============================================
        // ДИНАМИЧЕСКАЯ ЛОГИКА В ЗАВИСИМОСТИ ОТ ВЕТРА
        // ============================================
        if (weather) {
            float windStrength = weather->getParams().windStrength;
            Vec3 windDir = weather->getParams().windDirection;
            
            if (windStrength < 0.25f) {
                // ============================================
                // ШТИЛЬ: ОРИГИНАЛЬНАЯ ЛОГИКА (как до погоды)
                // ============================================
                float wave = sin(flake.phase * 2) * 0.3f;
                
                // Лёгкий постоянный дрейф (как в первой версии)
                flake.position.x += (config.windStrength + wave) * dt;
                flake.position.z += sin(flake.phase * 1.5f) * 0.2f * dt;
                
                // Вертикальное падение
                flake.position.y -= config.fallSpeed * dt;
                
            } else if (windStrength < 0.6f) {
                // ============================================
                // ВЕТЕР: плавный переход от штиля к ветру
                // ============================================
                float wave = sin(flake.phase * 2) * 0.3f;
                
                // Смешиваем оригинальное поведение с ветром
                float calmInfluence = (0.6f - windStrength) / 0.35f; // 1.0 при 0.25, 0.0 при 0.6
                
                // Оригинальный дрейф затухает
                float originalDrift = config.windStrength * calmInfluence;
                
                // Ветер усиливается
                float windInfluence = windStrength * 3.0f * (1.0f - calmInfluence * 0.5f);
                
                flake.position.x += (originalDrift + windDir.x * windInfluence + wave) * dt;
                flake.position.z += (sin(flake.phase * 1.5f) * 0.2f * calmInfluence + 
                                    windDir.z * windInfluence) * dt;
                
                // Падение замедляется с усилением ветра
                flake.position.y -= config.fallSpeed * (1.0f - windStrength * 0.2f) * dt;
                
            } else {
                // ============================================
                // ШТОРМ: почти горизонтально + турбулентность
                // ============================================
                float turbulence = sin(flake.phase * 5) * 0.5f;
                flake.position.x += (windDir.x * windStrength * 6.0f + turbulence) * dt;
                flake.position.z += (windDir.z * windStrength * 6.0f + turbulence * 0.7f) * dt;
                
                // В шторм снег падает медленнее (восходящие потоки)
                flake.position.y -= config.fallSpeed * 0.4f * dt;
                
                // Иногда снег ПОДНИМАЕТСЯ!
                if ((rand() % 100) < 5) {
                    flake.position.y += windStrength * 2.0f * dt;
                }
            }
        } else {
            // ============================================
            // НЕТ ПОГОДЫ: классическая логика (fallback)
            // ============================================
            float wave = sin(flake.phase * 2) * 0.3f;
            flake.position.x += (config.windStrength + wave) * dt;
            flake.position.y -= config.fallSpeed * dt;
            flake.position.z += sin(flake.phase * 1.5f) * 0.2f * dt;
        }
        
        // Респавн если ушла
        if (flake.position.y < playerPos.y - 5 || 
            (flake.position - playerPos).length() > config.spawnRadius) {
            respawnParticle(flake);
        }
    }
}
    
    void render() const override {
        glDisable(GL_LIGHTING);
        glEnable(GL_BLEND);
        glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
        glColor4f(1.0f, 1.0f, 1.0f, 0.8f);
        
        glPointSize(2.0f);
        glBegin(GL_POINTS);
        for (const auto& flake : particles) {
            glVertex3f(flake.position.x, flake.position.y, flake.position.z);
        }
        glEnd();
        
        glDisable(GL_BLEND);
        glEnable(GL_LIGHTING);
    }

    int getCount() const { return particles.size(); }
};
// ============================================================================
// Земля
// ============================================================================
class GroundSystem : public IRenderable {
public:
    void render() const override {
        glDisable(GL_LIGHTING);
        glColor3f(0.9f, 0.9f, 0.95f);
        
        glBegin(GL_QUADS);
        float size = 2000.0f;
        glVertex3f(-size, 0, -size);
        glVertex3f( size, 0, -size);
        glVertex3f( size, 0,  size);
        glVertex3f(-size, 0,  size);
        glEnd();
        
        // ← УДАЛЕНЫ ЛИНИИ СЕТКИ
    }
};

// ============================================================================
// Игрок
// ============================================================================
class Player : public IUpdatable {
private:
    Vec3 position;
    Camera& camera;
    const GameConfig::PlayerConfig& config;
    std::map<int, bool> keys;
    InfiniteWorld* world;
    // ← ДОБАВЬ ЭТИ ПОЛЯ:
    Vec3 velocity;              // Текущая скорость
    Vec3 targetVelocity;        // Желаемая скорость
    float acceleration;         // Ускорение
    float deceleration;         // Замедление
    float maxSpeed;

    // ← ДОБАВЬ:
    int snowballCount;          // Количество снежков
    int maxSnowballs;           // Максимум
    float collectCooldown;      // Кулдаун сбора
    float collectTimer;

    CameraMode cameraMode;
bool noclip;
public:

    Player(Camera& cam, const GameConfig::PlayerConfig& cfg)
        : position(0, cfg.height, 0), camera(cam), config(cfg), world(nullptr),
          velocity(0, 0, 0),           // ← ДОБАВЬ
          targetVelocity(0, 0, 0),     // ← ДОБАВЬ
          acceleration(20.0f),          // ← ДОБАВЬ (чем больше - быстрее разгон)
          deceleration(15.0f),          // ← ДОБАВЬ (чем больше - быстрее торможение)
          maxSpeed(cfg.moveSpeed),
          snowballCount(0),
          maxSnowballs(10),
          collectCooldown(0.5f),
          collectTimer(0) {     // ← ДОБАВЬ
        camera.setPosition(position);
        // В конструкторе:
cameraMode = CAMERA_FIRST_PERSON;
noclip = false;
    }

    // Метод переключения:
void toggleSpectatorMode() {
    if (cameraMode == CAMERA_FIRST_PERSON) {
        cameraMode = CAMERA_SPECTATOR;
        noclip = true;
        std::cout << "👻 Spectator mode ON (fly + noclip)" << std::endl;
    } else {
        cameraMode = CAMERA_FIRST_PERSON;
        noclip = false;
        std::cout << "🚶 First-person mode" << std::endl;
    }
}

bool isSpectatorMode() const { return cameraMode == CAMERA_SPECTATOR; }
    void setWorld(InfiniteWorld* w) { world = w; }
    
    void handleKeyPress(int key, bool pressed) {
        keys[key] = pressed;
    }

    void handleMouseMove(float deltaX, float deltaY) {
        // Валидация: отсекаем аномально большие значения
        const float maxDelta = MAX_MOUSE_DELTA;
        
        if (abs(deltaX) > maxDelta || abs(deltaY) > maxDelta) {
            // Логируем подозрительное поведение
            static int anomalyCount = 0;
            anomalyCount++;
            if (anomalyCount < 5) {  // Не спамим логами
                std::cout << "⚠️  Anomalous mouse input detected: dx=" 
                         << deltaX << ", dy=" << deltaY << std::endl;
            }
            
            // Clamp к допустимым значениям
            deltaX = std::max(-maxDelta, std::min(maxDelta, deltaX));
            deltaY = std::max(-maxDelta, std::min(maxDelta, deltaY));
        }
        
        // Применяем rotation с валидированными значениями
        camera.rotate(deltaX * config.mouseSensitivity, 
                     -deltaY * config.mouseSensitivity);
    }

    // ← ДОБАВЬ ЭТИ МЕТОДЫ:
    void resetAllKeys() {
        keys.clear();
        std::cout << "🔄 All keys reset" << std::endl;
    }
    
    void printKeyStates() const {
        std::cout << "🎮 Active keys: ";
        bool hasKeys = false;
        for (const auto& [key, pressed] : keys) {
            if (pressed) {
                std::cout << "'" << (char)key << "' ";
                hasKeys = true;
            }
        }
        if (!hasKeys) std::cout << "(none)";
        std::cout << std::endl;
    }

    void update(float dt) override {
    // Обновление камеры (ВСЕГДА!)
    camera.updateSmooth(dt);
    
    // РЕЖИМ СПЕКТАТОРА
    if (cameraMode == CAMERA_SPECTATOR) {
        float speed = maxSpeed * 3.0f; // В 3 раза быстрее
        
        Vec3 forward = camera.getForward();
        Vec3 right = camera.getRight();
        Vec3 up(0, 1, 0);
        
        Vec3 movement(0, 0, 0);
        
        if (keys['w'] || keys['W']) movement += forward;
        if (keys['s'] || keys['S']) movement -= forward;
        if (keys['d'] || keys['D']) movement += right;
        if (keys['a'] || keys['A']) movement -= right;
        if (keys[' ']) movement += up; // Space = вверх
        if (keys['c'] || keys['C']) movement -= up; // C = вниз
        
        if (movement.length() > 0.01f) {
            movement = movement.normalized();
            position += movement * speed * dt;
        }
        
        camera.setPosition(position);
        
        if (world) {
            world->updatePlayerPosition(position);
        }
        
        return; // Выходим, остальное не нужно
    }
    
    // ОБЫЧНЫЙ РЕЖИМ
    Vec3 inputDirection(0, 0, 0);
    Vec3 forward = camera.getForward();
    forward.y = 0;
    forward = forward.normalized();
    Vec3 right = camera.getRight();
    
    if (keys['w'] || keys['W']) inputDirection += forward;
    if (keys['s'] || keys['S']) inputDirection -= forward;
    if (keys['d'] || keys['D']) inputDirection += right;
    if (keys['a'] || keys['A']) inputDirection -= right;
    
    // Нормализуем направление (чтобы по диагонали не было быстрее)
    if (inputDirection.length() > 0.01f) {
        inputDirection = inputDirection.normalized();
        targetVelocity = inputDirection * maxSpeed;
    } else {
        targetVelocity = Vec3(0, 0, 0);
    }
    
    // Плавная интерполяция скорости
    if (targetVelocity.length() > 0.01f) {
        // Ускорение
        Vec3 delta = targetVelocity - velocity;
        float deltaLen = delta.length();
        
        if (deltaLen > 0.01f) {
            Vec3 accelDir = delta.normalized();
            float accelAmount = std::min(acceleration * dt, deltaLen);
            velocity += accelDir * accelAmount;
        }
    } else {
        // Торможение
        float currentSpeed = velocity.length();
        
        if (currentSpeed > 0.01f) {
            Vec3 decelDir = velocity.normalized();
            float decelAmount = std::min(deceleration * dt, currentSpeed);
            velocity -= decelDir * decelAmount;
            
            // Полная остановка при малой скорости
            if (velocity.length() < 0.1f) {
                velocity = Vec3(0, 0, 0);
            }
        }
    }
    
    // Обновление кулдауна сбора
    if (collectTimer > 0) {
        collectTimer -= dt;
    }
    
    // Применяем движение
    if (velocity.length() > 0.01f) {
        Vec3 newPosition = position + velocity * dt;
        newPosition.y = config.height;
        
        // Коллизии (только если НЕ noclip!)
        if (world && !noclip) {
            Vec3 correction;
            if (world->checkCollision(newPosition, config.radius, correction)) {
                newPosition += correction;
                
                // Скольжение вдоль стены
                Vec3 slideDir = velocity - (correction.normalized() * velocity.dot(correction.normalized()));
                if (slideDir.length() > 0.01f) {
                    Vec3 slidePos = position + slideDir.normalized() * (velocity.length() * dt * 0.5f);
                    slidePos.y = config.height;
                    Vec3 slideCorrection;
                    if (!world->checkCollision(slidePos, config.radius, slideCorrection)) {
                        newPosition = slidePos;
                    }
                }
            }
        }
        
        position = newPosition;
        camera.setPosition(position);
        
        if (world) {
            world->updatePlayerPosition(position);
        }
    }
}
    bool canCollectSnow() const {
        return snowballCount < maxSnowballs && collectTimer <= 0;
    }
    
    void collectSnow() {
        if (canCollectSnow()) {
            snowballCount++;
            collectTimer = collectCooldown;
            std::cout << "❄️ Collected snow! (" << snowballCount << "/" << maxSnowballs << ")" << std::endl;
        }
    }
    
    bool hasSnowballs() const {
        return snowballCount > 0;
    }
    
    bool useSnowball() {
        if (snowballCount > 0) {
            snowballCount--;
            return true;
        }
        return false;
    }
    
    int getSnowballCount() const { return snowballCount; }
    int getMaxSnowballs() const { return maxSnowballs; }

    // ← ДОБАВЬ ЭТОТ МЕТОД:
    void teleportTo(const Vec3& newPos) {
        position = newPos;
        position.y = config.height; // Высота игрока
        camera.setPosition(position);
        
        if (world) {
            world->updatePlayerPosition(position);
        }
        
        std::cout << "🌀 Teleported to (" << (int)newPos.x << ", " 
                  << (int)newPos.z << ")" << std::endl;
    }

    Vec3 getPosition() const { return position; }
};

// ============================================================================
// 🎵 АУДИО СИСТЕМА (OpenAL)
// ============================================================================
#include <AL/al.h>
#include <AL/alc.h>
#include <sndfile.h>
#include <vector>
#include <string>
#include <map>

class AudioSystem {
private:
    ALCdevice* device;
    ALCcontext* context;
    
    struct Sound {
        ALuint buffer;
        std::string name;
    };
    
    struct AudioSource {
        ALuint source;
        bool isMusic;
        float baseVolume;
        bool looping;
    };
    
    std::map<std::string, Sound> sounds;
    std::map<std::string, AudioSource> sources;
    
    float masterVolume;
    float musicVolume;
    float sfxVolume;
    
    bool loadWAV(const std::string& filename, ALuint& buffer) {
        SF_INFO sfInfo;
        SNDFILE* file = sf_open(filename.c_str(), SFM_READ, &sfInfo);
        
        if (!file) {
            std::cerr << "❌ Failed to open audio file: " << filename << std::endl;
            return false;
        }
        
        std::vector<short> samples(sfInfo.frames * sfInfo.channels);
        sf_readf_short(file, samples.data(), sfInfo.frames);
        sf_close(file);
        
        ALenum format;
        if (sfInfo.channels == 1) {
            format = AL_FORMAT_MONO16;
        } else if (sfInfo.channels == 2) {
            format = AL_FORMAT_STEREO16;
        } else {
            std::cerr << "❌ Unsupported channel count: " << sfInfo.channels << std::endl;
            return false;
        }
        
        alGenBuffers(1, &buffer);
        alBufferData(buffer, format, samples.data(), 
                    samples.size() * sizeof(short), sfInfo.samplerate);
        
        ALenum error = alGetError();
        if (error != AL_NO_ERROR) {
            std::cerr << "❌ OpenAL error: " << error << std::endl;
            return false;
        }
        
        std::cout << "✅ Loaded: " << filename << " (" 
                  << sfInfo.frames << " frames, " 
                  << sfInfo.channels << " channels)" << std::endl;
        
        return true;
    }
    
public:
    AudioSystem() : device(nullptr), context(nullptr),
                   masterVolume(1.0f), musicVolume(0.5f), sfxVolume(0.8f) {}
    
    ~AudioSystem() {
        cleanup();
    }
    
    bool initialize() {
        device = alcOpenDevice(nullptr);
        if (!device) {
            std::cerr << "❌ Failed to open OpenAL device" << std::endl;
            return false;
        }
        
        context = alcCreateContext(device, nullptr);
        if (!context) {
            std::cerr << "❌ Failed to create OpenAL context" << std::endl;
            alcCloseDevice(device);
            return false;
        }
        
        alcMakeContextCurrent(context);
        
        std::cout << "🔊 OpenAL initialized" << std::endl;
        std::cout << "   Device: " << alcGetString(device, ALC_DEVICE_SPECIFIER) << std::endl;
        
        return true;
    }
    
    void cleanup() {
        for (auto& [name, src] : sources) {
            alDeleteSources(1, &src.source);
        }
        sources.clear();
        
        for (auto& [name, snd] : sounds) {
            alDeleteBuffers(1, &snd.buffer);
        }
        sounds.clear();
        
        if (context) {
            alcMakeContextCurrent(nullptr);
            alcDestroyContext(context);
        }
        
        if (device) {
            alcCloseDevice(device);
        }
        
        std::cout << "🔇 Audio system cleaned up" << std::endl;
    }
    
    bool loadSound(const std::string& name, const std::string& filename) {
        if (sounds.find(name) != sounds.end()) {
            std::cout << "⚠️  Sound '" << name << "' already loaded" << std::endl;
            return true;
        }
        
        Sound sound;
        sound.name = name;
        
        if (!loadWAV(filename, sound.buffer)) {
            return false;
        }
        
        sounds[name] = sound;
        return true;
    }
    
    void createSource(const std::string& name, bool isMusic = false, bool looping = false) {
        if (sources.find(name) != sources.end()) {
            return;
        }
        
        AudioSource src;
        alGenSources(1, &src.source);
        src.isMusic = isMusic;
        src.baseVolume = isMusic ? musicVolume : sfxVolume;
        src.looping = looping;
        
        alSourcef(src.source, AL_GAIN, src.baseVolume * masterVolume);
        alSourcei(src.source, AL_LOOPING, looping ? AL_TRUE : AL_FALSE);
        
        sources[name] = src;
    }
    
    void playSound(const std::string& soundName, const std::string& sourceName, 
                   float volume = 1.0f, bool positional = false, 
                   const Vec3& position = Vec3(0,0,0)) {
        
        auto soundIt = sounds.find(soundName);
        if (soundIt == sounds.end()) {
            std::cerr << "❌ Sound not found: " << soundName << std::endl;
            return;
        }
        
        auto sourceIt = sources.find(sourceName);
        if (sourceIt == sources.end()) {
            createSource(sourceName, false, false);
            sourceIt = sources.find(sourceName);
        }
        
        AudioSource& src = sourceIt->second;
        
        alSourcei(src.source, AL_BUFFER, soundIt->second.buffer);
        alSourcef(src.source, AL_GAIN, volume * src.baseVolume * masterVolume);
        
        if (positional) {
            alSourcei(src.source, AL_SOURCE_RELATIVE, AL_FALSE);
            alSource3f(src.source, AL_POSITION, position.x, position.y, position.z);
        } else {
            alSourcei(src.source, AL_SOURCE_RELATIVE, AL_TRUE);
            alSource3f(src.source, AL_POSITION, 0, 0, 0);
        }
        
        alSourcePlay(src.source);
    }
    
    void playMusic(const std::string& soundName, const std::string& sourceName = "music") {
        createSource(sourceName, true, true);
        playSound(soundName, sourceName, 1.0f, false);
    }
    
    void stopSound(const std::string& sourceName) {
        auto it = sources.find(sourceName);
        if (it != sources.end()) {
            alSourceStop(it->second.source);
        }
    }
    
    void pauseSound(const std::string& sourceName) {
        auto it = sources.find(sourceName);
        if (it != sources.end()) {
            alSourcePause(it->second.source);
        }
    }
    
    void resumeSound(const std::string& sourceName) {
        auto it = sources.find(sourceName);
        if (it != sources.end()) {
            ALint state;
            alGetSourcei(it->second.source, AL_SOURCE_STATE, &state);
            if (state == AL_PAUSED) {
                alSourcePlay(it->second.source);
            }
        }
    }
    
    bool isPlaying(const std::string& sourceName) {
        auto it = sources.find(sourceName);
        if (it != sources.end()) {
            ALint state;
            alGetSourcei(it->second.source, AL_SOURCE_STATE, &state);
            return state == AL_PLAYING;
        }
        return false;
    }
    
    void setListenerPosition(const Vec3& position, const Vec3& forward, const Vec3& up) {
        alListener3f(AL_POSITION, position.x, position.y, position.z);
        
        ALfloat orientation[] = {
            forward.x, forward.y, forward.z,
            up.x, up.y, up.z
        };
        alListenerfv(AL_ORIENTATION, orientation);
    }
    
    void setMasterVolume(float volume) {
        masterVolume = std::max(0.0f, std::min(1.0f, volume));
        updateAllVolumes();
    }
    
    void setMusicVolume(float volume) {
        musicVolume = std::max(0.0f, std::min(1.0f, volume));
        updateAllVolumes();
    }
    
    void setSFXVolume(float volume) {
        sfxVolume = std::max(0.0f, std::min(1.0f, volume));
        updateAllVolumes();
    }
    
    void updateAllVolumes() {
        for (auto& [name, src] : sources) {
            float vol = src.isMusic ? musicVolume : sfxVolume;
            alSourcef(src.source, AL_GAIN, vol * masterVolume);
        }
    }
    
    float getMasterVolume() const { return masterVolume; }
    float getMusicVolume() const { return musicVolume; }
    float getSFXVolume() const { return sfxVolume; }
};
// ============================================================================
// Игровой мир
// ============================================================================
class GameWorld {
private:
    std::unique_ptr<SnowSystem> snowSystem;
    std::unique_ptr<InfiniteWorld> infiniteWorld;
    std::unique_ptr<GroundSystem> groundSystem;
    std::unique_ptr<Player> player;
    std::unique_ptr<Camera> camera;
    
    GameConfig config;
    float lastTime;
    int frameCount;
    float fpsTimer;
    
    int centerX, centerY;
    bool cursorLocked;
    bool ignoreNextMouseEvent;
    bool isFullscreen;
    int windowPosX, windowPosY;
    
    // ← ДОБАВЬ ЭТИ ПОЛЯ ДЛЯ ТУМАНА:
    struct FogParams {
        float r, g, b;
        float density;
    };
    
    FogParams currentFog;
    FogParams targetFog;
    float fogTransitionSpeed;

    Vec3 lightDirection;

    std::unique_ptr<WeatherSystem> weatherSystem;   // ← ДОБАВЬ
    std::unique_ptr<DebrisSystem> debrisSystem;

    std::unique_ptr<SnowballManager> snowballManager; // ← ДОБАВЬ
    bool mouseLeftPressed; // ← ДОБАВЬ
    std::unique_ptr<AudioSystem> audioSystem; // 🎵 АУДИО

    // ✅ ДОБАВЬ:
    std::unique_ptr<Logger> logger;
    std::unique_ptr<MetricsCollector> metrics;
    
    int currentFPS;
public:
    GameWorld() : lastTime(0), frameCount(0), fpsTimer(0), 
                  cursorLocked(true), ignoreNextMouseEvent(true), 
                  isFullscreen(false), windowPosX(100), windowPosY(100),
                  fogTransitionSpeed(0.5f) { // ← ДОБАВЬ (скорость перехода)

        // ✅ ДОБАВЬ В САМОМ НАЧАЛЕ:
    logger = std::make_unique<Logger>("winterfall.log", LOG_INFO, true, true);
    logger->info("🎮 WINTERFALL ENGINE - Starting...");
    logger->info("Version: 1.0");
    
    metrics = std::make_unique<MetricsCollector>(*logger, 30.0f);

        centerX = config.display.width / 2;
        centerY = config.display.height / 2;
        
        // Инициализация тумана городом (по умолчанию)
        currentFog = {0.2f, 0.25f, 0.35f, 0.008f};
        targetFog = currentFog;
        
        camera = std::make_unique<Camera>(Vec3(0, config.player.height, 0));
        player = std::make_unique<Player>(*camera, config.player);
        infiniteWorld = std::make_unique<InfiniteWorld>(config);
        groundSystem = std::make_unique<GroundSystem>();
        
        player->setWorld(infiniteWorld.get());
        infiniteWorld->updatePlayerPosition(player->getPosition());

        snowballManager = std::make_unique<SnowballManager>(); // ← ДОБАВЬ
        mouseLeftPressed = false; // ← ДОБАВЬ

        weatherSystem = std::make_unique<WeatherSystem>();
        snowSystem = std::make_unique<SnowSystem>(config.snow);
        snowSystem->setWeather(weatherSystem.get()); // ← ДОБАВЬ
        
        debrisSystem = std::make_unique<DebrisSystem>(*weatherSystem, 120);
        
        // 🎵 ИНИЦИАЛИЗАЦИЯ АУДИО
audioSystem = std::make_unique<AudioSystem>();
if (!audioSystem->initialize()) {
    std::cerr << "⚠️  Audio disabled" << std::endl;
    audioSystem.reset();
} else {
    std::cout << "🎵 Audio ready!" << std::endl;
    // РАСКОММЕНТИРУЙ КОГДА ДОБАВИШЬ ФАЙЛЫ:
    audioSystem->loadSound("ambient", "sounds/snowfall.wav");
    audioSystem->loadSound("wind", "sounds/34338__erh__wind.wav");
    audioSystem->loadSound("throw", "sounds/493224__marchon11__throw.wav");
    audioSystem->playMusic("ambient", "music");
}
        setupLighting();
        updateFogTarget(player->getPosition()); // Начальная настройка
        applyFog();

        lastTime = glutGet(GLUT_ELAPSED_TIME) / 1000.0f;

        logger->info("✅ GameWorld initialized successfully");
    }

    ~GameWorld() {
    if (metrics) {
        metrics->generateFinalReport();
    }
    if (logger) {
        logger->info("🎮 GameWorld shutting down");
    }
}
    void teleportToCity() {
        if (!player) return;
        
        // Телепорт в центральный город (0, 0)
        Vec3 cityPos(5.0f, config.player.height, 5.0f);
        player->teleportTo(cityPos);
        
        std::cout << "🏙️ Teleported to CITY CENTER" << std::endl;
    }
    
    void teleportToForest() {
        if (!player) return;
        
        // Телепорт в лес (далеко от городов)
        // Ищем координаты где точно будет DEEP_FOREST
        Vec3 forestPos(600.0f, config.player.height, 600.0f);
        player->teleportTo(forestPos);
        
        std::cout << "🌲 Teleported to DEEP FOREST" << std::endl;
    }
    
    // ДОБАВЬ ФУНКЦИЮ ПЕРЕКЛЮЧЕНИЯ:
    void toggleFullscreen() {
        isFullscreen = !isFullscreen;
        
        if (isFullscreen) {
            // Сохраняем текущую позицию окна
            windowPosX = glutGet(GLUT_WINDOW_X);
            windowPosY = glutGet(GLUT_WINDOW_Y);
            
            // Сохраняем оконные размеры
            config.display.windowedWidth = config.display.width;
            config.display.windowedHeight = config.display.height;
            
            // Переход в полноэкранный режим
            glutFullScreen();
            
            // Получаем размеры экрана
            config.display.width = glutGet(GLUT_SCREEN_WIDTH);
            config.display.height = glutGet(GLUT_SCREEN_HEIGHT);
            
            std::cout << "Fullscreen ON: " << config.display.width << "x" << config.display.height << std::endl;
        } else {
            // Возврат в оконный режим
            config.display.width = config.display.windowedWidth;
            config.display.height = config.display.windowedHeight;
            
            glutReshapeWindow(config.display.width, config.display.height);
            glutPositionWindow(windowPosX, windowPosY);
            
            std::cout << "Fullscreen OFF: " << config.display.width << "x" << config.display.height << std::endl;
        }
        
        // Обновляем центр экрана для курсора
        updateScreenCenter();
        
        // Принудительный reshape
        reshapeWindow(config.display.width, config.display.height);
    }
    
    // ДОБАВЬ ФУНКЦИЮ ОБНОВЛЕНИЯ ЦЕНТРА:
    void updateScreenCenter() {
        centerX = config.display.width / 2;
        centerY = config.display.height / 2;
        
        // Сбрасываем курсор в новый центр
        if (cursorLocked) {
            ignoreNextMouseEvent = true;
            glutWarpPointer(centerX, centerY);
        }
    }
    
    // ДОБАВЬ ФУНКЦИЮ ДЛЯ ВНЕШНЕГО ВЫЗОВА RESHAPE:
    void reshapeWindow(int w, int h) {
        if (h == 0) h = 1;
        
        config.display.width = w;
        config.display.height = h;
        
        glViewport(0, 0, w, h);
        glMatrixMode(GL_PROJECTION);
        glLoadIdentity();
        gluPerspective(config.display.fov, (float)w / h, 
                      config.display.nearPlane, config.display.farPlane);
        glMatrixMode(GL_MODELVIEW);
        
        updateScreenCenter();
        
        std::cout << "Window reshaped: " << w << "x" << h << std::endl;
    }
    
    void setupLighting() {
        glEnable(GL_LIGHTING);
        glEnable(GL_LIGHT0);
        
        // Направленный свет сверху (как солнце)
        GLfloat light_position[] = {0.0f, 1.0f, 0.0f, 0.0f}; // w=0 = направленный
        GLfloat light_ambient[] = {0.4f, 0.4f, 0.45f, 1.0f};  // Увеличено
        GLfloat light_diffuse[] = {0.8f, 0.8f, 0.9f, 1.0f};   // Ярче
        GLfloat light_specular[] = {0.5f, 0.5f, 0.6f, 1.0f};
        
        glLightfv(GL_LIGHT0, GL_POSITION, light_position);
        glLightfv(GL_LIGHT0, GL_AMBIENT, light_ambient);
        glLightfv(GL_LIGHT0, GL_DIFFUSE, light_diffuse);
        glLightfv(GL_LIGHT0, GL_SPECULAR, light_specular);
        
        // Глобальное окружающее освещение
        GLfloat global_ambient[] = {0.3f, 0.3f, 0.35f, 1.0f};
        glLightModelfv(GL_LIGHT_MODEL_AMBIENT, global_ambient);
        
        // Двустороннее освещение
        glLightModeli(GL_LIGHT_MODEL_TWO_SIDE, GL_TRUE);
    }

    void handleWindowFocus(bool focused) {
        if (!focused && player) {
            player->resetAllKeys();
            std::cout << "🔄 Window lost focus - keys reset" << std::endl;
        }
    }

    void updateFogTarget(const Vec3& playerPos) {
        BiomeType biome = infiniteWorld->getCurrentBiome(playerPos);

                    // ← ДОБАВЬ: Детект смены биома
        static BiomeType lastBiome = CITY_CENTER;
        if (biome != lastBiome) {
            std::string biomeName;
            switch(biome) {
                case CITY_CENTER: biomeName = "CITY CENTER"; break;
                case CITY_OUTSKIRTS: biomeName = "CITY OUTSKIRTS"; break;
                case TRANSITION: biomeName = "TRANSITION ZONE"; break;
                case FOREST_EDGE: biomeName = "FOREST EDGE"; break;
                case DEEP_FOREST: biomeName = "DEEP FOREST"; break;
            }
            std::cout << "🌍 Entered biome: " << biomeName 
                    << " (fog: " << (int)(targetFog.density * 1000) << ")" << std::endl;
            lastBiome = biome;
        }

        // Определяем параметры тумана для биома
        switch(biome) {
            case CITY_CENTER:
                targetFog = {0.2f, 0.25f, 0.35f, 0.008f}; // Лёгкий городской туман
                break;
                
            case CITY_OUTSKIRTS:
                targetFog = {0.22f, 0.27f, 0.33f, 0.01f}; // Чуть гуще
                break;
                
            case TRANSITION:
                targetFog = {0.25f, 0.3f, 0.3f, 0.015f}; // Переходная зона
                break;
                
            case FOREST_EDGE:
                targetFog = {0.25f, 0.32f, 0.27f, 0.025f}; // Зеленоватый, густеет
                break;
                
            case DEEP_FOREST:
                targetFog = {0.22f, 0.35f, 0.25f, 0.045f}; // ОЧЕНЬ густой зелёный туман
                break;
        }
    }
    
    void applyFog() {
        glEnable(GL_FOG);
        glFogi(GL_FOG_MODE, GL_EXP2);
        
        GLfloat fogColor[4] = {currentFog.r, currentFog.g, currentFog.b, 1.0f};
        glFogfv(GL_FOG_COLOR, fogColor);
        glFogf(GL_FOG_DENSITY, currentFog.density);
        glHint(GL_FOG_HINT, GL_NICEST);
        
        // Обновляем цвет фона под туман
        glClearColor(currentFog.r, currentFog.g, currentFog.b, 1.0f);
    }
    
    void updateLighting() {
        // Свет следует за игроком (точечный)
        Vec3 playerPos = player->getPosition();
        GLfloat light_position[] = {playerPos.x, playerPos.y + 30.0f, playerPos.z, 1.0f};
        glLightfv(GL_LIGHT0, GL_POSITION, light_position);
    }
    
    void toggleCursorLock() {
        cursorLocked = !cursorLocked;
        if (cursorLocked) {
            glutSetCursor(GLUT_CURSOR_NONE);
            glutWarpPointer(centerX, centerY);
            ignoreNextMouseEvent = true;
        } else {
            glutSetCursor(GLUT_CURSOR_INHERIT);
        }
    }

    void generateMetricsReport() {
        if (metrics) {
            Vec3 pos = player->getPosition();
            BiomeType biome = infiniteWorld->getCurrentBiome(pos);
            metrics->generateReport(
                pos,
                infiniteWorld->getActiveChunkCount(),
                0,  // birds
                snowSystem->getCount(),
                currentFPS
            );
        }
    }

    bool isCursorLocked() const { return cursorLocked; }
    void setIgnoreNextMouseEvent(bool ignore) { ignoreNextMouseEvent = ignore; }
    bool shouldIgnoreMouseEvent() const { return ignoreNextMouseEvent; }
    int getCenterX() const { return centerX; }
    int getCenterY() const { return centerY; }
    
    void update() {
    float currentTime = glutGet(GLUT_ELAPSED_TIME) / 1000.0f;
    float dt = currentTime - lastTime;
    lastTime = currentTime;
    
    // ✅ ФИКС: Ограничение deltaTime
    const float MAX_DT = 0.1f;  // 100ms максимум
    if (dt > MAX_DT) {
        std::cout << "⚠️ Large dt: " << dt << "s → clamped to " << MAX_DT << std::endl;
        dt = MAX_DT;
    }
    
    // ✅ ФИКС: Пропуск кадра после паузы
    if (dt > 1.0f) {
        std::cout << "⚠️ Game paused, skipping frame (dt=" << dt << "s)" << std::endl;
        return;
    }
    
    player->update(dt);

        Vec3 playerPos = player->getPosition();
    Vec3 playerForward = camera->getForward(); // ← ДОБАВЬ

    weatherSystem->update(dt);
        debrisSystem->setPlayerPosition(playerPos);
        debrisSystem->update(dt);

        // ← ДОБАВЬ: Обновление frustum
    camera->updateFrustum(
        config.display.fov,
        (float)config.display.width / config.display.height,
        config.display.nearPlane,
        config.display.farPlane
    );
    
        infiniteWorld->update(dt, playerPos, playerForward);
        snowSystem->setPlayerPosition(player->getPosition());
        snowSystem->update(dt);

        // 🎵 ОБНОВЛЕНИЕ СЛУШАТЕЛЯ
if (audioSystem) {
    audioSystem->setListenerPosition(
        camera->getPosition(),
        camera->getForward(),
        camera->getUp()
    );
}
        fpsTimer += dt;
        frameCount++;
        snowballManager->update(dt);
        infiniteWorld->checkSnowballBirdInteractions(*snowballManager);
        
        if (fpsTimer >= 1.0f) {
        Vec3 pos = player->getPosition();
        
        // Вычисляем FPS
        currentFPS = frameCount;
        
        // ✅ Получаем текущий биом
        BiomeType currentBiome = infiniteWorld->getCurrentBiome(pos);
        
        // ✅ Обновляем метрики
        if (metrics) {
            metrics->update(
                1.0f,  // dt для метрик (1 секунда)
                currentBiome,
                pos,
                infiniteWorld->getActiveChunkCount(),
                0,  // TODO: получить количество птиц из entityManager
                snowSystem->getCount(),  // Нужно добавить этот метод
                currentFPS
            );
        }
        
        std::string title = config.display.title + " | FPS: " + std::to_string(frameCount) +
                          " | Snow: " + std::to_string(player->getSnowballCount()) + "/" + 
                          std::to_string(player->getMaxSnowballs()) +
                          " | Wind: " + std::to_string((int)(weatherSystem->getParams().windStrength * 100)) + "%";
        glutSetWindowTitle(title.c_str());
        
        frameCount = 0;
        fpsTimer = 0;
    }
    }
    
    void render() {

        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
        glLoadIdentity();
        
        camera->applyView();
        
        // Обновляем позицию света каждый кадр
        updateLighting();
        
        groundSystem->render();

        // ← ДОБАВЬ LOD настройки и передай параметры:
    LODSettings lodSettings;
    lodSettings.highDistance = 40.0f;      // Было 30
    lodSettings.mediumDistance = 80.0f;    // Было 60
    lodSettings.lowDistance = 150.0f;      // Было 100
    lodSettings.cullDistance = 250.0f;     // Было 150 ← ВАЖНО!
    
        infiniteWorld->render(camera->getFrustum(), camera->getPosition(), lodSettings);

        debrisSystem->render();

        snowballManager->render();
        glPointSize(2.0f);
        snowSystem->render();

         glDisable(GL_DEPTH_TEST);  // ← Отключаем depth test для лучей
    
    infiniteWorld->renderWindowsOnly(camera->getFrustum(), camera->getPosition(), lodSettings);
    
    glEnable(GL_DEPTH_TEST);   // ← Включаем обратно

        glutSwapBuffers();
    }

    void cycleWeather() { weatherSystem->cycleWeather(); }

    // ← ДОБАВЬ МЕТОДЫ:
    void handleCollectSnow() {
        Vec3 playerPos = player->getPosition();
        SnowPile* pile = infiniteWorld->findNearbySnowPile(playerPos, 2.5f);
        
        if (pile && pile->canCollect() && player->canCollectSnow()) {
            pile->collect();
            player->collectSnow();
        } else if (!pile) {
            std::cout << "❌ No snow pile nearby" << std::endl;
        } else if (!pile->canCollect()) {
            std::cout << "❌ Snow pile is empty" << std::endl;
        } else {
            std::cout << "❌ Inventory full!" << std::endl;
        }
    }
    
    void handleThrowSnowball() {
        if (!player->hasSnowballs()) {
            std::cout << "❌ No snowballs! Press E near snow pile" << std::endl;
            return;
        }
        
        if (player->useSnowball()) {
            Vec3 origin = player->getPosition();
            origin.y += 1.5f; // Бросаем от уровня глаз
            
            Vec3 direction = camera->getForward();
            
            snowballManager->throwSnowball(origin, direction, 18.0f);

            // 🎵 ЗВУК БРОСКА
if (audioSystem) {
    audioSystem->playSound("throw", "throw_sfx", 1.0f);
}
        }
    }
    
    void handleMouseClick(bool pressed) {
        mouseLeftPressed = pressed;
        if (pressed) {
            handleThrowSnowball();
        }
    }

    // 🎵 УПРАВЛЕНИЕ ЗВУКОМ
void toggleMusic() {
    if (!audioSystem) return;
    if (audioSystem->isPlaying("music")) {
        audioSystem->pauseSound("music");
        std::cout << "🔇 Music paused" << std::endl;
    } else {
        audioSystem->resumeSound("music");
        std::cout << "🔊 Music resumed" << std::endl;
    }
}

void increaseVolume() {
    if (!audioSystem) return;
    float vol = audioSystem->getMasterVolume() + 0.1f;
    audioSystem->setMasterVolume(vol);
    std::cout << "🔊 Volume: " << (int)(vol * 100) << "%" << std::endl;
}

void decreaseVolume() {
    if (!audioSystem) return;
    float vol = audioSystem->getMasterVolume() - 0.1f;
    audioSystem->setMasterVolume(vol);
    std::cout << "🔉 Volume: " << (int)(vol * 100) << "%" << std::endl;
}

    Player* getPlayer() { return player.get(); }
    const GameConfig& getConfig() const { return config; }
};

// ============================================================================
// GLUT Callbacks
// ============================================================================
GameWorld* g_game = nullptr;

void displayCallback() {
    if (g_game) {
        g_game->update();
        g_game->render();
    }
}

void reshapeCallback(int w, int h) {
    if (g_game) {
        g_game->reshapeWindow(w, h);
    }
}

void keyboardCallback(unsigned char key, int x, int y) {
    if (key == 27) exit(0);

    // V = Toggle spectator
    if (key == 'v' || key == 'V') {
        if (g_game && g_game->getPlayer()) {
            g_game->getPlayer()->toggleSpectatorMode();
        }
        return;
    }
    // ✅ ДОБАВЬ:
    // Ctrl+M - Manual metrics report
    if (key == 13) { // Enter
        g_game->generateMetricsReport();
        return;
    }
    
    if (key == 'l' || key == 'L') {
        if (g_game) g_game->toggleCursorLock();
    }
    if (key == 'p' || key == 'P') { // ← ДОБАВЬ
        if (g_game) g_game->cycleWeather();
    }
    // ← ДОБАВЬ:
    if (key == 'e' || key == 'E') {
        if (g_game) g_game->handleCollectSnow();
    }

    // 🎵 УПРАВЛЕНИЕ ЗВУКОМ
if (key == 'm' || key == 'M') {
    if (g_game) g_game->toggleMusic();
}
if (key == '+' || key == '=') {
    if (g_game) g_game->increaseVolume();
}
if (key == '-' || key == '_') {
    if (g_game) g_game->decreaseVolume();
}
    if (g_game && g_game->getPlayer()) {
        g_game->getPlayer()->handleKeyPress(key, true);
    }
}

// ← ДОБАВЬ НОВЫЙ CALLBACK:
void mouseCallback(int button, int state, int x, int y) {
    if (!g_game) return;
    
    if (button == GLUT_LEFT_BUTTON) {
        if (state == GLUT_DOWN) {
            g_game->handleMouseClick(true);
        } else {
            g_game->handleMouseClick(false);
        }
    }
}

void keyboardUpCallback(unsigned char key, int x, int y) {
    if (g_game && g_game->getPlayer()) {
        g_game->getPlayer()->handleKeyPress(key, false);
    }
}

// Обработчик функциональных клавиш (F1-F12)
void specialKeyCallback(int key, int x, int y) {
    if (!g_game) return;
    
    switch(key) {
        case GLUT_KEY_F11:
            // Переключение полноэкранного режима
            g_game->toggleFullscreen();
            break;
            
        case GLUT_KEY_F1:
            // Телепорт в город
            g_game->teleportToCity();
            break;
            
        case GLUT_KEY_F2:
            // Телепорт в лес
            g_game->teleportToForest();
            break;
    }
}

void motionCallback(int x, int y) {
    if (!g_game || !g_game->isCursorLocked()) return;
    
    int centerX = g_game->getCenterX();
    int centerY = g_game->getCenterY();
    
    // Вычисляем дельту
    int deltaX = x - centerX;
    int deltaY = y - centerY;
    
    // Игнорируем события если курсор УЖЕ в центре (от warpPointer)
    if (abs(deltaX) <= 1 && abs(deltaY) <= 1) {
        return;
    }
    
    // Защита от экстремальных значений (баги драйверов, читы)    // ← ДОБАВЬ ВСЁ ЭТО
    const int SANITY_CHECK = 2000;  // Больше размера любого экрана
    if (abs(deltaX) > SANITY_CHECK || abs(deltaY) > SANITY_CHECK) {
        // Логируем и игнорируем событие
        static int insaneCount = 0;
        if (insaneCount < 3) {
            std::cout << "❌ Insane mouse delta rejected: dx=" 
                     << deltaX << ", dy=" << deltaY << std::endl;
            insaneCount++;
        }
        glutWarpPointer(centerX, centerY);
        return;
    }
    // ← КОНЕЦ ДОБАВЛЕНИЯ
    
    // Игнорируем первое событие после захвата курсора
    if (g_game->shouldIgnoreMouseEvent()) {
        g_game->setIgnoreNextMouseEvent(false);
        glutWarpPointer(centerX, centerY);
        return;
    }
    
    // Применяем движение камеры
    if (g_game->getPlayer()) {
        g_game->getPlayer()->handleMouseMove((float)deltaX, (float)deltaY);
    }
    
    // Возвращаем курсор в центр
    glutWarpPointer(centerX, centerY);
}

void passiveMotionCallback(int x, int y) {
    motionCallback(x, y);
}

void idleCallback() {
    glutPostRedisplay();
}

void windowStatusCallback(int state) {
    if (g_game) {
        // GLUT_NOT_VISIBLE или GLUT_HIDDEN
        if (state == GLUT_NOT_VISIBLE || state == GLUT_HIDDEN) {
            g_game->handleWindowFocus(false);
        } else if (state == GLUT_VISIBLE) {
            g_game->handleWindowFocus(true);
        }
    }
}

// ============================================================================
// MAIN
// ============================================================================
// ============================================================================
// MAIN
// ============================================================================
int main(int argc, char** argv) {
    #ifdef _WIN32
        // Переключаем консоль Windows в UTF-8
        SetConsoleOutputCP(CP_UTF8);
        SetConsoleCP(CP_UTF8);
        
        // Включаем поддержку ANSI escape codes (для эмодзи)
        HANDLE hOut = GetStdHandle(STD_OUTPUT_HANDLE);
        DWORD dwMode = 0;
        GetConsoleMode(hOut, &dwMode);
        dwMode |= ENABLE_VIRTUAL_TERMINAL_PROCESSING;
        SetConsoleMode(hOut, dwMode);
    #endif
    
    // ========================================
    // 🔥 EPIC INTRO
    // ========================================
    std::cout << "\n";
    std::cout << "██╗    ██╗██╗███╗   ██╗████████╗███████╗██████╗ ███████╗ █████╗ ██╗     ██╗     \n";
    std::cout << "██║    ██║██║████╗  ██║╚══██╔══╝██╔════╝██╔══██╗██╔════╝██╔══██╗██║     ██║     \n";
    std::cout << "██║ █╗ ██║██║██╔██╗ ██║   ██║   █████╗  ██████╔╝█████╗  ███████║██║     ██║     \n";
    std::cout << "██║███╗██║██║██║╚██╗██║   ██║   ██╔══╝  ██╔══██╗██╔══╝  ██╔══██║██║     ██║     \n";
    std::cout << "╚███╔███╔╝██║██║ ╚████║   ██║   ███████╗██║  ██║██║     ██║  ██║███████╗███████╗\n";
    std::cout << " ╚══╝╚══╝ ╚═╝╚═╝  ╚═══╝   ╚═╝   ╚══════╝╚═╝  ╚═╝╚═╝     ╚═╝  ╚═╝╚══════╝╚══════╝\n";
    std::cout << "                        ENGINE v1.0 - Infinite Worlds                          \n";
    std::cout << "\n";
    
    glutInit(&argc, argv);
    // В main(), перед glutCreateWindow():
glutInitDisplayMode(GLUT_DOUBLE | GLUT_RGB | GLUT_DEPTH | GLUT_MULTISAMPLE);
    
    GameConfig config;
    glutInitWindowSize(config.display.width, config.display.height);
    glutInitWindowPosition(100, 100);
    glutCreateWindow(config.display.title.c_str());
    
    GLenum err = glewInit();
    if (err != GLEW_OK) {
        std::cerr << "GLEW Error: " << glewGetErrorString(err) << std::endl;
        return -1;
    }
    // После glEnable(GL_DEPTH_TEST); добавь:
glEnable(GL_MULTISAMPLE);
glHint(GL_MULTISAMPLE_FILTER_HINT_NV, GL_NICEST);
    glEnable(GL_DEPTH_TEST);
    glClearColor(config.fogColor.r, config.fogColor.g, config.fogColor.b, 1.0f);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    
    g_game = new GameWorld();
    
    glutDisplayFunc(displayCallback);
    glutReshapeFunc(reshapeCallback);
    glutKeyboardFunc(keyboardCallback);
    glutKeyboardUpFunc(keyboardUpCallback);
    glutSpecialFunc(specialKeyCallback);
    glutMotionFunc(motionCallback);
    glutMouseFunc(mouseCallback);
    glutPassiveMotionFunc(passiveMotionCallback);
    glutIdleFunc(idleCallback);
    glutWindowStatusFunc(windowStatusCallback);
    
    glutSetCursor(GLUT_CURSOR_NONE);
    
    std::cout << "═══════════════════════════════════════════════════════════════════════════════\n";
    std::cout << "🎮 CONTROLS:\n";
    std::cout << "   WASD       - Movement\n";
    std::cout << "   Mouse      - Look around\n";
    std::cout << "   L          - Toggle cursor lock\n";
    std::cout << "   P          - Cycle weather (Calm → Windy → Storm)\n";
    std::cout << "   F1         - Teleport to City Center\n";
    std::cout << "   F2         - Teleport to Deep Forest\n";
    std::cout << "   F11        - Toggle fullscreen\n";
    std::cout << "   ESC        - Exit\n";
    std::cout << "\n";
    std::cout << "🌟 FEATURES:\n";
    std::cout << "   ✓ Infinite procedural generation (Voronoi cities)\n";
    std::cout << "   ✓ Dynamic biomes (City → Transition → Forest)\n";
    std::cout << "   ✓ Chunk streaming system\n";
    std::cout << "   ✓ Frustum culling + LOD optimization\n";
    std::cout << "   ✓ Weather system (wind affects snow & debris)\n";
    std::cout << "   ✓ Smart AI birds (pecking, walking, flying)\n";
    std::cout << "   ✓ Volumetric window lights\n";
    std::cout << "   ✓ SOLID architecture + Data-driven design\n";
    std::cout << "═══════════════════════════════════════════════════════════════════════════════\n";
    std::cout << "\n";
    std::cout << "🚀 Launching...\n\n";
    
    glutMainLoop();
    
    delete g_game;
    return 0;
}
