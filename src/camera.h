#ifndef CAMERA_H
#define CAMERA_H
#define GLM_ENABLE_EXPERIMENTAL

#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <iostream>
#include <vector>
#include <cmath>
#include <glm/gtx/norm.hpp>
#include <chrono>

// Defines several possible options for camera movement.
enum Camera_Movement {
    FORWARD,
    BACKWARD,
    LEFT,
    RIGHT
};

// Default camera values
const float YAW = -90.0f;
const float PITCH = -20.0f;
const float SPEED = 1.0f;
const float SENSITIVITY = 0.1f;
const float ZOOM = 50.0f;
const float FIXED_HEIGHT = 1.32f;
const float SLIDE_EPSILON = 0.01f;  // Погрешность для скольжения

// Параметры покачивания (bob)
const float BOB_FREQUENCY = 2.0f;    // Частота покачивания (шагов в секунду)
const float BOB_HORIZONTAL_AMPLITUDE = 0.045f;  // Амплитуда горизонтального покачивания
const float BOB_VERTICAL_AMPLITUDE = 0.025f;    // Амплитуда вертикального покачивания
const float BOB_SMOOTHING = 5.0f;    // Скорость сглаживания покачивания
const float BOB_RUN_MULTIPLIER = 1.5f; // Множитель при беге

// Точка для полигона коридора
struct Point {
    float x, z;
    Point(float x = 0, float z = 0) : x(x), z(z) {}
    
    glm::vec2 toVec2() const { return glm::vec2(x, z); }
};

// Камера с фиксированной высотой, ограничением движения и покачиванием
class Camera
{
private:
    // Вершины коридора (полигон)
    std::vector<Point> corridorPolygon;
    
    // Переменные для покачивания
    float bobTimer;
    float bobHorizontalOffset;
    float bobVerticalOffset;
    float lastHorizontalBob;
    float lastVerticalBob;
    float bobSpeedMultiplier;
    bool isMoving;
    bool isRunning;
    
    // Таймер для анимации
    std::chrono::steady_clock::time_point lastUpdateTime;
    
    // Проверка, находится ли точка внутри полигона
    bool isPointInPolygon(float x, float z) const
    {
        int n = corridorPolygon.size();
        if (n < 3) return false;
        
        bool inside = false;
        for (int i = 0, j = n - 1; i < n; j = i++) {
            float xi = corridorPolygon[i].x, yi = corridorPolygon[i].z;
            float xj = corridorPolygon[j].x, yj = corridorPolygon[j].z;
            
            bool intersect = ((yi > z) != (yj > z)) &&
                            (x < (xj - xi) * (z - yi) / (yj - yi) + xi);
            if (intersect) inside = !inside;
        }
        return inside;
    }
    
    // Проверка, находится ли точка близко к границе
    bool isPointNearBorder(float x, float z, float threshold = 0.1f) const
    {
        int n = corridorPolygon.size();
        float minDistSq = std::numeric_limits<float>::max();
        
        for (int i = 0; i < n; i++) {
            int j = (i + 1) % n;
            Point p1 = corridorPolygon[i];
            Point p2 = corridorPolygon[j];
            
            glm::vec2 seg = p2.toVec2() - p1.toVec2();
            glm::vec2 pt(x, z);
            glm::vec2 p1v = p1.toVec2();
            
            float segLengthSq = glm::dot(seg, seg);
            if (segLengthSq < 0.0001f) continue;
            
            float t = glm::dot(pt - p1v, seg) / segLengthSq;
            t = glm::clamp(t, 0.0f, 1.0f);
            
            glm::vec2 projection = p1v + seg * t;
            float distSq = glm::distance2(pt, projection);
            
            if (distSq < minDistSq) {
                minDistSq = distSq;
            }
        }
        
        return std::sqrt(minDistSq) < threshold;
    }
    
    // Получить нормаль к ближайшей стене
    glm::vec2 getWallNormal(float x, float z) const
    {
        int n = corridorPolygon.size();
        float minDistSq = std::numeric_limits<float>::max();
        glm::vec2 closestNormal(0.0f);
        
        for (int i = 0; i < n; i++) {
            int j = (i + 1) % n;
            Point p1 = corridorPolygon[i];
            Point p2 = corridorPolygon[j];
            
            glm::vec2 seg = p2.toVec2() - p1.toVec2();
            glm::vec2 pt(x, z);
            glm::vec2 p1v = p1.toVec2();
            
            glm::vec2 normal(-seg.y, seg.x);
            normal = glm::normalize(normal);
            
            glm::vec2 midPoint = p1v + seg * 0.5f;
            glm::vec2 testPoint = midPoint + normal * 0.1f;
            
            if (!isPointInPolygon(testPoint.x, testPoint.y)) {
                normal = -normal;
            }
            
            float segLengthSq = glm::dot(seg, seg);
            if (segLengthSq < 0.0001f) continue;
            
            float t = glm::dot(pt - p1v, seg) / segLengthSq;
            t = glm::clamp(t, 0.0f, 1.0f);
            
            glm::vec2 projection = p1v + seg * t;
            float distSq = glm::distance2(pt, projection);
            
            if (distSq < minDistSq) {
                minDistSq = distSq;
                closestNormal = normal;
            }
        }
        
        return closestNormal;
    }
    
    // Проекция вектора на плоскость
    glm::vec2 projectOnPlane(const glm::vec2& vector, const glm::vec2& normal) const
    {
        float dotProduct = glm::dot(vector, normal);
        return vector - normal * dotProduct;
    }
    
    // Вывод координат в консоль
    void printCoordinates()
    {
        // std::cout << "Position: (" << Position.x << ", " << Position.z << ")" << std::endl;
    }
    
    // Обновление векторов камеры с учетом покачивания
    void updateCameraVectors()
    {
        glm::vec3 front;
        front.x = cos(glm::radians(Yaw)) * cos(glm::radians(Pitch));
        front.y = sin(glm::radians(Pitch));
        front.z = sin(glm::radians(Yaw)) * cos(glm::radians(Pitch));
        Front = glm::normalize(front);
        
        Right = glm::normalize(glm::cross(Front, WorldUp));
        Up = glm::normalize(glm::cross(Right, Front));
    }
    
    // Обновление покачивания камеры
    void updateBob(float deltaTime)
    {
        auto now = std::chrono::steady_clock::now();
        float delta = deltaTime;
        
        // Обновляем таймер покачивания если двигаемся
        if (isMoving) {
            bobTimer += delta * BOB_FREQUENCY * bobSpeedMultiplier;
            if (bobTimer > 2 * M_PI) {
                bobTimer -= 2 * M_PI;
            }
        } else {
            // Плавно возвращаемся к нулю когда стоим
            bobTimer = 0.0f;
        }
        
        // Вычисляем новые значения покачивания
        float targetHorizontalBob = 0.0f;
        float targetVerticalBob = 0.0f;
        
        if (isMoving) {
            // Синусоидальное покачивание для реалистичности
            targetHorizontalBob = sin(bobTimer * 2.0f) * BOB_HORIZONTAL_AMPLITUDE * bobSpeedMultiplier;
            targetVerticalBob = abs(sin(bobTimer)) * BOB_VERTICAL_AMPLITUDE * bobSpeedMultiplier;
        }
        
        // Плавная интерполяция к целевым значениям
        float smoothFactor = BOB_SMOOTHING * delta;
        bobHorizontalOffset = glm::mix(lastHorizontalBob, targetHorizontalBob, smoothFactor);
        bobVerticalOffset = glm::mix(lastVerticalBob, targetVerticalBob, smoothFactor);
        
        lastHorizontalBob = bobHorizontalOffset;
        lastVerticalBob = bobVerticalOffset;
        
        // Обновляем время последнего обновления
        lastUpdateTime = now;
    }
    
    // Применение покачивания к позиции камеры
    void applyBobToPosition()
    {
        // Создаем временную позицию с покачиванием
        glm::vec3 bobbedPosition = OriginalPosition;
        
        // Горизонтальное покачивание (в сторону от направления движения)
        if (isMoving) {
            glm::vec3 rightVector = glm::normalize(glm::cross(Front, WorldUp));
            bobbedPosition += rightVector * bobHorizontalOffset;
        }
        
        // Вертикальное покачивание
        bobbedPosition.y += bobVerticalOffset;
        
        // Обновляем фактическую позицию камеры
        Position = bobbedPosition;
    }
    
public:
    // camera Attributes
    glm::vec3 Position;
    glm::vec3 OriginalPosition;  // Позиция без покачивания
    glm::vec3 Front;
    glm::vec3 Up;
    glm::vec3 Right;
    glm::vec3 WorldUp;
    
    // euler Angles
    float Yaw;
    float Pitch;
    
    // camera options
    float MovementSpeed;
    float MouseSensitivity;
    float Zoom;
    float FixedHeight;
    
    // Флаг для контроля вывода
    bool shouldPrintCoordinates;
    
    // constructor with vectors
    Camera(glm::vec3 position = glm::vec3(0.0f, FIXED_HEIGHT, 0.0f), 
           glm::vec3 up = glm::vec3(0.0f, 1.0f, 0.0f), 
           float yaw = YAW, 
           float pitch = PITCH,
           float fixedHeight = FIXED_HEIGHT) 
        : Front(glm::vec3(0.0f, 0.0f, -1.0f)), 
          MovementSpeed(SPEED), 
          MouseSensitivity(SENSITIVITY), 
          Zoom(ZOOM),
          FixedHeight(fixedHeight),
          shouldPrintCoordinates(true),
          bobTimer(0.0f),
          bobHorizontalOffset(0.0f),
          bobVerticalOffset(0.0f),
          lastHorizontalBob(0.0f),
          lastVerticalBob(0.0f),
          bobSpeedMultiplier(1.0f),
          isMoving(false),
          isRunning(false)
    {
        Position = position;
        Position.y = FixedHeight;
        OriginalPosition = Position;
        WorldUp = up;
        Yaw = yaw;
        Pitch = pitch;
        
        lastUpdateTime = std::chrono::steady_clock::now();
        
        // Инициализация полигона коридора
        initializeCorridor();
        
        updateCameraVectors();
        printCoordinates();
    }
    
    // constructor with scalar values
    Camera(float posX, float posY, float posZ, 
           float upX, float upY, float upZ, 
           float yaw, float pitch,
           float fixedHeight = FIXED_HEIGHT)
        : Front(glm::vec3(0.0f, 0.0f, -1.0f)), 
          MovementSpeed(SPEED), 
          MouseSensitivity(SENSITIVITY), 
          Zoom(ZOOM),
          FixedHeight(fixedHeight),
          shouldPrintCoordinates(true),
          bobTimer(0.0f),
          bobHorizontalOffset(0.0f),
          bobVerticalOffset(0.0f),
          lastHorizontalBob(0.0f),
          lastVerticalBob(0.0f),
          bobSpeedMultiplier(1.0f),
          isMoving(false),
          isRunning(false)
    {
        Position = glm::vec3(posX, FixedHeight, posZ);
        OriginalPosition = Position;
        WorldUp = glm::vec3(upX, upY, upZ);
        Yaw = yaw;
        Pitch = pitch;
        
        lastUpdateTime = std::chrono::steady_clock::now();
        
        // Инициализация полигона коридора
        initializeCorridor();
        
        updateCameraVectors();
        printCoordinates();
    }
    
    // Инициализация полигона коридора
    void initializeCorridor()
    {
        corridorPolygon.push_back(Point(-0.6f, 2.2f));
        corridorPolygon.push_back(Point(-0.6f, -7.7f));
        corridorPolygon.push_back(Point(-0.64f, -8.6f));
        corridorPolygon.push_back(Point(-0.19f, -8.9f));
        corridorPolygon.push_back(Point(0.7f, -9.1f));
        corridorPolygon.push_back(Point(3.2f, -9.1f));
        corridorPolygon.push_back(Point(3.2f, -7.7f));
        corridorPolygon.push_back(Point(0.7f, -7.7f));
        corridorPolygon.push_back(Point(0.7f, 2.2f));
        
        // std::cout << "Corridor initialized with " << corridorPolygon.size() << " points" << std::endl;
    }
    
    // returns the view matrix with bob effect
    glm::mat4 GetViewMatrix()
    {
        // Применяем покачивание к текущей позиции
        glm::vec3 viewPosition = Position;
        
        // Если двигаемся, добавляем дополнительное смещение для направления взгляда
        if (isMoving) {
            // Небольшой наклон при ходьбе для реалистичности
            glm::vec3 bobbedFront = Front;
            glm::vec3 bobbedUp = Up;
            
            // Легкий наклон в сторону покачивания
            float tiltAmount = bobHorizontalOffset * 10.0f; // Множитель наклона
            glm::quat tilt = glm::angleAxis(glm::radians(tiltAmount), Front);
            bobbedUp = tilt * bobbedUp;
            
            return glm::lookAt(viewPosition, viewPosition + bobbedFront, bobbedUp);
        }
        
        return glm::lookAt(viewPosition, viewPosition + Front, Up);
    }
    
    // Обработка клавиатуры со скольжением и покачиванием
    void ProcessKeyboard(Camera_Movement direction, float deltaTime, bool isRunningKeyPressed = false)
    {
        // Обновляем состояние движения
        isMoving = true;
        isRunning = isRunningKeyPressed;
        bobSpeedMultiplier = isRunning ? BOB_RUN_MULTIPLIER : 1.0f;
        
        float velocity = MovementSpeed * deltaTime * (isRunning ? 2.0f : 1.0f);
        glm::vec3 moveDirection3D;
        
        switch (direction) {
            case FORWARD:
                moveDirection3D = glm::normalize(glm::vec3(Front.x, 0.0f, Front.z));
                break;
            case BACKWARD:
                moveDirection3D = -glm::normalize(glm::vec3(Front.x, 0.0f, Front.z));
                break;
            case LEFT:
                moveDirection3D = -glm::normalize(glm::vec3(Right.x, 0.0f, Right.z));
                break;
            case RIGHT:
                moveDirection3D = glm::normalize(glm::vec3(Right.x, 0.0f, Right.z));
                break;
        }
        
        glm::vec2 moveDirection(moveDirection3D.x, moveDirection3D.z);
        glm::vec2 currentPos(OriginalPosition.x, OriginalPosition.z);
        
        glm::vec2 desiredPos = currentPos + moveDirection * velocity;
        
        if (isPointInPolygon(desiredPos.x, desiredPos.y)) {
            OriginalPosition.x = desiredPos.x;
            OriginalPosition.z = desiredPos.y;
            OriginalPosition.y = FixedHeight;
        } else {
            glm::vec2 wallNormal = getWallNormal(currentPos.x, currentPos.y);
            
            if (glm::length(wallNormal) > 0.001f) {
                glm::vec2 slideDirection = projectOnPlane(moveDirection, wallNormal);
                
                if (glm::length(slideDirection) > 0.001f) {
                    slideDirection = glm::normalize(slideDirection);
                    
                    float slideStep = velocity;
                    glm::vec2 slidePos = currentPos;
                    bool foundValidSlide = false;
                    
                    for (int i = 0; i < 10; i++) {
                        slidePos = currentPos + slideDirection * slideStep;
                        
                        if (isPointInPolygon(slidePos.x, slidePos.y)) {
                            glm::vec2 newWallNormal = getWallNormal(slidePos.x, slidePos.y);
                            if (glm::dot(wallNormal, newWallNormal) > 0.7f) {
                                foundValidSlide = true;
                                break;
                            }
                        }
                        slideStep *= 0.8f;
                    }
                    
                    if (foundValidSlide) {
                        OriginalPosition.x = slidePos.x;
                        OriginalPosition.z = slidePos.y;
                        OriginalPosition.y = FixedHeight;
                        // if (shouldPrintCoordinates) {
                        //     std::cout << "Sliding along wall: ";
                        // }
                    } else {
                        isMoving = false; // Не можем двигаться
                        // if (shouldPrintCoordinates) {
                        //     std::cout << "Blocked by wall: ";
                        // }
                        updateBob(deltaTime);
                        applyBobToPosition();
                        return;
                    }
                } else {
                    isMoving = false;
                    // if (shouldPrintCoordinates) {
                    //     std::cout << "Movement blocked by wall: ";
                    // }
                    updateBob(deltaTime);
                    applyBobToPosition();
                    return;
                }
            } else {
                isMoving = false;
                // if (shouldPrintCoordinates) {
                //     std::cout << "Cannot determine wall: ";
                // }
                updateBob(deltaTime);
                applyBobToPosition();
                return;
            }
        }
        
        // Обновляем покачивание и применяем его к позиции
        updateBob(deltaTime);
        applyBobToPosition();
        
        if (shouldPrintCoordinates) {
            printCoordinates();
        }
    }
    
    // Остановка движения (вызывать когда клавиши отпущены)
    void StopMovement(float deltaTime)
    {
        isMoving = false;
        updateBob(deltaTime);
        applyBobToPosition();
    }
    
    // Обновление камеры (вызывать каждый кадр)
    void Update(float deltaTime)
    {
        if (!isMoving) {
            updateBob(deltaTime);
            applyBobToPosition();
        }
    }
    
    // Обработка движения мыши
    void ProcessMouseMovement(float xoffset, float yoffset, GLboolean constrainPitch = true)
    {
        xoffset *= MouseSensitivity;
        yoffset *= MouseSensitivity;
        
        Yaw += xoffset;
        Pitch += yoffset;
        
        if (constrainPitch) {
            if (Pitch > 89.0f)
                Pitch = 89.0f;
            if (Pitch < -89.0f)
                Pitch = -89.0f;
        }
        
        updateCameraVectors();
        OriginalPosition.y = FixedHeight;
        Position.y = OriginalPosition.y + bobVerticalOffset;
    }
    
    // Обработка колесика мыши
    void ProcessMouseScroll(float yoffset)
    {
        float oldZoom = Zoom;
        Zoom -= (float)yoffset;
        if (Zoom < 10.0f)
            Zoom = 10.0f;
        if (Zoom > 50.0f)
            Zoom = 50.0f;
        
        if (shouldPrintCoordinates && Zoom != oldZoom) {
            std::cout << "Zoom: " << Zoom << std::endl;
        }
    }
    
    // Установка новой фиксированной высоты
    void SetFixedHeight(float newHeight)
    {
        FixedHeight = newHeight;
        OriginalPosition.y = FixedHeight;
        Position.y = FixedHeight + bobVerticalOffset;
        // if (shouldPrintCoordinates) {
        //     std::cout << "Height changed to: " << FixedHeight << std::endl;
        // }
    }
    
    // Получение текущей фиксированной высоты
    float GetFixedHeight() const
    {
        return FixedHeight;
    }
    
    // Проверка текущей позиции
    bool IsInsideCorridor() const
    {
        return isPointInPolygon(OriginalPosition.x, OriginalPosition.z);
    }
    
    // Принудительный вывод текущих координат
    void PrintCurrentCoordinates()
    {
        // printCoordinates();
        // std::cout << "Inside corridor: " << (IsInsideCorridor() ? "Yes" : "No") << std::endl;
        // std::cout << "Bob offsets - Horizontal: " << bobHorizontalOffset 
        //           << ", Vertical: " << bobVerticalOffset << std::endl;
    }
    
    // Включение/выключение автоматического вывода координат
    void SetCoordinatePrinting(bool enabled)
    {
        shouldPrintCoordinates = enabled;
    }
    
    // Установка параметров покачивания
    void SetBobParameters(float frequency = BOB_FREQUENCY,
                         float horizontalAmp = BOB_HORIZONTAL_AMPLITUDE,
                         float verticalAmp = BOB_VERTICAL_AMPLITUDE,
                         float smoothing = BOB_SMOOTHING)
    {
        bobTimer = 0.0f; // Сброс таймера при изменении параметров
        // Эти параметры можно сохранить как поля класса если нужно их динамически менять
        // std::cout << "Bob parameters updated" << std::endl;
    }
    
    // Включение/выключение эффекта покачивания
    void SetBobEnabled(bool enabled)
    {
        if (!enabled) {
            bobHorizontalOffset = 0.0f;
            bobVerticalOffset = 0.0f;
            lastHorizontalBob = 0.0f;
            lastVerticalBob = 0.0f;
            Position = OriginalPosition;
        }
        // std::cout << "Bob effect " << (enabled ? "enabled" : "disabled") << std::endl;
    }
};

#endif