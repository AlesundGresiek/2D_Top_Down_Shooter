#include <SFML/Graphics.hpp>
#include <SFML/Audio.hpp>
#include <cstdlib>
#include <ctime>
#include <cmath>
#include <string>
#include <fstream>

using namespace std;

class Game;

class Text : public sf::Text {
public:
    Text(const sf::Font& font, const string& str = "") : sf::Text(font, str) {}

    void center(sf::Vector2f position)
    {
        sf::FloatRect bounds = getLocalBounds();
        setOrigin(bounds.position + bounds.size / 2.f);
        setPosition(position);
    }

    void rightAlign(sf::Vector2f topRightPos)
    {
        sf::FloatRect bounds = getLocalBounds();
        setOrigin({bounds.position.x + bounds.size.x, bounds.position.y});
        setPosition(topRightPos);
    }
};

class SpriteOutline {
public:
    sf::Vector2f *points = nullptr;
    int count = 0;

    static bool isOutlinePixel(const sf::Image& img, unsigned int x, unsigned int y)
    {
        if (img.getPixel({x, y}).a == 0)
            return false;

        sf::Vector2u size = img.getSize();
        if (x == 0 || y == 0 || x + 1 == size.x || y + 1 == size.y)
            return true;

        return img.getPixel({x - 1, y}).a == 0 ||
               img.getPixel({x + 1, y}).a == 0 ||
               img.getPixel({x, y - 1}).a == 0 ||
               img.getPixel({x, y + 1}).a == 0;
    }

    void buildFromImage(const sf::Image& img)
    {
        if (points != nullptr)
        {
            delete[] points;
            points = nullptr;
            count = 0;
        }

        sf::Vector2u size = img.getSize();
        int total = 0;

        for (unsigned int y = 0; y < size.y; y++)
        {
            for (unsigned int x = 0; x < size.x; x++)
            {
                if (isOutlinePixel(img, x, y))
                    total++;
            }
        }

        if (total == 0)
            return;

        points = new sf::Vector2f[total];
        int idx = 0;

        for (unsigned int y = 0; y < size.y; y++)
        {
            for (unsigned int x = 0; x < size.x; x++)
            {
                if (isOutlinePixel(img, x, y))
                    points[idx++] = sf::Vector2f((float)x + 0.5f, (float)y + 0.5f);
            }
        }
        count = total;
    }

    ~SpriteOutline()
    {
        delete[] points;
    }
};

// Base-from-member helper so image & texture load before sf::Sprite(tex) runs
struct SpriteData {
    sf::Image img;
    sf::Texture tex;
    bool loaded = false;

    SpriteData(const string& filename)
    {
        if (img.loadFromFile(filename) && tex.loadFromImage(img))
            loaded = true;
    }
};

class Sprite : private SpriteData, public sf::Sprite {
public:
    Sprite(const string& filename) : SpriteData(filename), sf::Sprite(tex) {}

    bool isLoaded() const { return loaded; }
    const sf::Image& getImage() const { return img; }

    void scaleToSize(float targetWidth, float targetHeight)
    {
        sf::Vector2u texSize = getTexture().getSize();
        if (texSize.x > 0 && texSize.y > 0)
            setScale({targetWidth / texSize.x, targetHeight / texSize.y});
    }

    void centerOrigin()
    {
        sf::Vector2u texSize = getTexture().getSize();
        setOrigin({texSize.x / 2.f, texSize.y / 2.f});
    }

    bool containsPoint(sf::Vector2f point) const
    {
        if (!getGlobalBounds().contains(point))
            return false;

        sf::Vector2f local = getInverseTransform().transformPoint(point);
        sf::Vector2u size = img.getSize();

        int x = (int)local.x;
        int y = (int)local.y;

        if (x < 0 || y < 0 || x >= (int)size.x || y >= (int)size.y)
            return false;

        return img.getPixel({(unsigned int)x, (unsigned int)y}).a > 0;
    }

    bool pixelsCollide(const Sprite& other, const SpriteOutline& otherOutline) const
    {
        if (!getGlobalBounds().findIntersection(other.getGlobalBounds()).has_value())
            return false;

        const sf::Transform& otherTransform = other.getTransform();
        for (int i = 0; i < otherOutline.count; i++)
            if (containsPoint(otherTransform.transformPoint(otherOutline.points[i])))
                return true;

        return false;
    }
};

class Person {
private:
    int hp;
    float speed;
    sf::RectangleShape body{sf::Vector2f({75.f, 75.f})};

public:
    Person(int eHp, float eSpeed) : hp(eHp), speed(eSpeed) {}

    int getHp() const { return hp; }
    void setHp(int newHp) { hp = newHp; }
    void changeHp(int amount) { hp += amount; }

    float getSpeed() const { return speed; }
    void setSpeed(float newSpeed) { speed = newSpeed; }

    sf::Vector2f getPosition() const { return body.getPosition(); }
    void setPosition(sf::Vector2f pos) { body.setPosition(pos); }
    void setBodySize(sf::Vector2f size) { body.setSize(size); }
    void moveBody(sf::Vector2f offset) { body.move(offset); }
};

class Player : public Person {
private:
    sf::VertexArray trajectory{sf::PrimitiveType::Lines, 2};
    float rotationDeg = 0.f;

public:
    Player() : Person(100, 400.f)
    {
        setBodySize({100.f, 100.f});
        trajectory[0].color = sf::Color::Red;
        trajectory[1].color = sf::Color::Red;
    }

    float getRotationDeg() const { return rotationDeg; }
    void setRotationDeg(float deg) { rotationDeg = deg; }

    void setTrajectory(sf::Vector2f start, sf::Vector2f end)
    {
        trajectory[0].position = start;
        trajectory[1].position = end;
    }
    sf::Vector2f getTrajectoryStart() const { return trajectory[0].position; }
    sf::Vector2f getTrajectoryEnd() const { return trajectory[1].position; }
    void drawTrajectory(sf::RenderWindow& window) const { window.draw(trajectory); }

    void movePlayer(float deltaTime, sf::Sound& walkSound, sf::Clock& walkSoundClock)
    {
        bool moved = false;
        sf::Vector2f latestPlayerPosition = getPosition();

        if (sf::Keyboard::isKeyPressed(sf::Keyboard::Key::W) && latestPlayerPosition.y > 0.f)
        {
            moveBody({0.f, -getSpeed() * deltaTime});
            moved = true;
        }
        if (sf::Keyboard::isKeyPressed(sf::Keyboard::Key::A) && latestPlayerPosition.x > 0.f)
        {
            moveBody({-getSpeed() * deltaTime, 0.f});
            moved = true;
        }
        if (sf::Keyboard::isKeyPressed(sf::Keyboard::Key::S) && latestPlayerPosition.y < 800.f)
        {
            moveBody({0.f, getSpeed() * deltaTime});
            moved = true;
        }
        if (sf::Keyboard::isKeyPressed(sf::Keyboard::Key::D) && latestPlayerPosition.x < 1500.f)
        {
            moveBody({getSpeed() * deltaTime, 0.f});
            moved = true;
        }

        if (moved && walkSoundClock.getElapsedTime().asMilliseconds() >= 300)
        {
            walkSound.play();
            walkSoundClock.restart();
        }
    }
};

class Enemy : public Person {
private:
    sf::Vector2f spawnPosition;
    bool isSpawned = false;
    bool isHit = false;
    sf::Clock hitClock;

public:
    Enemy(int eHp, float eSpeed) : Person(eHp, eSpeed) {}

    virtual void reset() = 0;

    bool getIsSpawned() const { return isSpawned; }
    bool getIsHit() const { return isHit; }
    void clearHit() { isHit = false; }
    int getHitElapsedMs() const { return hitClock.getElapsedTime().asMilliseconds(); }

    void reduceHealth(int damageDealt)
    {
        changeHp(-damageDealt);
        isHit = true;
        hitClock.restart();
    }

    void generatePosition(sf::Vector2f playerPosition)
    {
        float dx, dy, distance;
        do
        {
            spawnPosition.x = 50 + rand() % 1476;
            spawnPosition.y = 50 + rand() % 776;

            dx = spawnPosition.x - playerPosition.x;
            dy = spawnPosition.y - playerPosition.y;

            distance = std::sqrt(dx * dx + dy * dy);
        } while (distance < 400.f);
        setPosition(spawnPosition);
    }

    void spawn(sf::Vector2f playerPosition)
    {
        isSpawned = true;
        generatePosition(playerPosition);
    }

    void kill()
    {
        isSpawned = false;
        isHit = false;
        reset();
    }

    void moveEnemy(sf::Vector2f latestPlayerPosition, float deltaTime)
    {
        sf::Vector2f direction = latestPlayerPosition - getPosition();
        float length = std::sqrt(direction.x * direction.x + direction.y * direction.y);

        if (length != 0.f)
        {
            direction /= length;
            moveBody(direction * getSpeed() * deltaTime);
        }
    }
};

class NormalEnemy : public Enemy {
public:
    NormalEnemy() : Enemy(100, 150.f) {}

    void reset() override
    {
        setHp(100);
        setSpeed(150.f);
    }
};

class FastEnemy : public Enemy {
public:
    FastEnemy() : Enemy(50, 300.f) {}

    void reset() override
    {
        setHp(50);
        setSpeed(300.f);
    }
};

class TankEnemy : public Enemy {
public:
    TankEnemy() : Enemy(200, 100.f) {}

    void reset() override
    {
        setHp(200);
        setSpeed(100.f);
    }
};

class Gun {
private:
    int baseDamage, magCapacity, magAmmo, fireRateinMS, totalReloadClicks, doneReloadClicks;
    bool state; // false = reloading, true = ready

public:
    Gun(int eBaseDamage,
        int eMagCapacity,
        int eMagAmmo,
        int eFireRateinMS,
        int eTotalReloadClicks,
        int eDoneReloadClicks)
        : baseDamage(eBaseDamage),
          magCapacity(eMagCapacity),
          magAmmo(eMagAmmo),
          fireRateinMS(eFireRateinMS),
          totalReloadClicks(eTotalReloadClicks),
          doneReloadClicks(eDoneReloadClicks),
          state(true) {}

    int getBaseDamage() const { return baseDamage; }
    int getMagCapacity() const { return magCapacity; }
    int getMagAmmo() const { return magAmmo; }
    int getFireRateInMS() const { return fireRateinMS; }
    int getTotalReloadClicks() const { return totalReloadClicks; }
    int getDoneReloadClicks() const { return doneReloadClicks; }
    bool getState() const { return state; }

    void setState(bool newState) { state = newState; }
    void decreaseAmmo() { magAmmo--; }

    void reload(sf::Sound *reloadSounds[5])
    {
        if (doneReloadClicks < totalReloadClicks && reloadSounds[doneReloadClicks] != nullptr)
            reloadSounds[doneReloadClicks]->play();

        doneReloadClicks++;
        if (doneReloadClicks == totalReloadClicks)
        {
            state = true;
            magAmmo = magCapacity;
            doneReloadClicks -= totalReloadClicks;
        }
    }
};

void updateButtonHover(sf::RectangleShape& button, sf::Vector2f mousePosF,
                       sf::Color normalColor, sf::Color hoverColor,
                       bool& wasHovered, sf::Sound& hoverSound)
{
    bool isHovered = button.getGlobalBounds().contains(mousePosF);
    if (isHovered)
    {
        if (!wasHovered)
            hoverSound.play();
        button.setFillColor(hoverColor);
        button.setOutlineColor(sf::Color::White);
        button.setOutlineThickness(4.f);
    }
    else
    {
        button.setFillColor(normalColor);
        button.setOutlineThickness(0.f);
    }
    wasHovered = isHovered;
}

class Window {
private:
    sf::RenderWindow window;
    sf::View view;
    bool isFullscreen;

public:
    Window()
        : window(sf::VideoMode({1920, 1080}), "2D Top-Down Shooter", sf::State::Fullscreen),
          view(sf::FloatRect({0.f, 0.f}, {1600.f, 900.f})),
          isFullscreen(true)
    {
        updateView(window.getSize());
        window.setView(view);
    }

    bool isOpen() const { return window.isOpen(); }
    void close() { window.close(); }
    void clear(sf::Color color = sf::Color::Black) { window.clear(color); }
    void display() { window.display(); }
    void applyView() { window.setView(view); }
    void draw(const sf::Drawable& drawable) { window.draw(drawable); }
    std::optional<sf::Event> pollEvent() { return window.pollEvent(); }
    sf::Vector2f getMouseCoords() const
    {
        return window.mapPixelToCoords(sf::Mouse::getPosition(window), view);
    }

    void updateView(sf::Vector2u windowSize)
    {
        if (windowSize.x == 0 || windowSize.y == 0)
            return;

        const float targetWidth = 1600.f;
        const float targetHeight = 900.f;
        const float windowRatio = (float)windowSize.x / (float)windowSize.y;
        const float viewRatio = targetWidth / targetHeight;

        float sizeX = 1.f;
        float sizeY = 1.f;
        float posX = 0.f;
        float posY = 0.f;

        if (windowRatio > viewRatio)
        {
            sizeX = viewRatio / windowRatio;
            posX = (1.f - sizeX) / 2.f;
        }
        else if (windowRatio < viewRatio)
        {
            sizeY = windowRatio / viewRatio;
            posY = (1.f - sizeY) / 2.f;
        }

        view.setViewport(sf::FloatRect({posX, posY}, {sizeX, sizeY}));
    }

    void toggleFullscreen()
    {
        isFullscreen = !isFullscreen;

        if (isFullscreen)
            window.create(sf::VideoMode::getDesktopMode(), "2D Top-Down Shooter", sf::State::Fullscreen);
        else
            window.create(sf::VideoMode({1600, 900}), "2D Top-Down Shooter", sf::State::Windowed);

        updateView(window.getSize());
        window.setView(view);
    }

    void drawHud(sf::Font& font,
                 int score, int roundCount, int enemiesToSpawnInRound, int enemiesSpawnedInRound,
                 const string& userName, Gun *g, int equippedGunType, bool showRoundTitle,
                 Sprite gunIconColored[5], Sprite gunIconWhite[5])
    {
        Text scoreText(font, "Score: " + std::to_string(score));
        scoreText.setCharacterSize(30);
        scoreText.setFillColor(sf::Color::White);
        scoreText.setPosition({20.f, 20.f});

        Text roundText(font, "Round: " + std::to_string(roundCount));
        roundText.setCharacterSize(30);
        roundText.setFillColor(sf::Color::White);
        roundText.setPosition({20.f, 56.f});

        Text totalEnemiesRoundText(font, "Total Enemies this round: " + std::to_string(enemiesToSpawnInRound));
        totalEnemiesRoundText.setCharacterSize(30);
        totalEnemiesRoundText.setFillColor(sf::Color::White);
        totalEnemiesRoundText.setPosition({20.f, 92.f});

        Text enemiesLeftRoundText(font, "Enemies Left to spawn this round: " + std::to_string(enemiesToSpawnInRound - enemiesSpawnedInRound));
        enemiesLeftRoundText.setCharacterSize(30);
        enemiesLeftRoundText.setFillColor(sf::Color::White);
        enemiesLeftRoundText.setPosition({20.f, 128.f});

        Text userNameText(font, userName);
        userNameText.setCharacterSize(30);
        userNameText.setFillColor(sf::Color::White);
        userNameText.rightAlign({1580.f, 20.f});

        Text ammoInfo(font, "Ammo: " + std::to_string(g->getMagAmmo()) + "/" + std::to_string(g->getMagCapacity()));
        ammoInfo.setCharacterSize(30);
        ammoInfo.setFillColor(sf::Color::White);
        ammoInfo.center({1380.f, 845.f});

        Text gunTypeText(font, "");
        gunTypeText.setCharacterSize(30);
        gunTypeText.setFillColor(sf::Color::White);
        switch (equippedGunType)
        {
            case 0: gunTypeText.setString("Pistol"); break;
            case 1: gunTypeText.setString("Sub Machine Gun"); break;
            case 2: gunTypeText.setString("Assault Rifle"); break;
            case 3: gunTypeText.setString("Designated Marksman Rifle"); break;
            case 4: gunTypeText.setString("Sniper Rifle"); break;
        }
        gunTypeText.center({1380.f, 800.f});

        if (!g->getState())
        {
            Text reloadingText(font, "Reloading...");
            reloadingText.setCharacterSize(30);
            reloadingText.setFillColor(sf::Color::White);
            reloadingText.center({1380.f, 710.f});

            Text reloadingClicksRemainingText(
                font, "Press R: " + std::to_string(g->getTotalReloadClicks() - g->getDoneReloadClicks()) + " more times");
            reloadingClicksRemainingText.setCharacterSize(30);
            reloadingClicksRemainingText.setFillColor(sf::Color::White);
            reloadingClicksRemainingText.center({1380.f, 750.f});

            window.draw(reloadingText);
            window.draw(reloadingClicksRemainingText);
        }

        if (showRoundTitle)
        {
            Text roundTitleText(font, "Round " + std::to_string(roundCount) + "!");
            roundTitleText.setCharacterSize(96);
            roundTitleText.setFillColor(sf::Color::Yellow);
            roundTitleText.center({800.f, 450.f});
            window.draw(roundTitleText);
        }

        float iconY = 650.f;
        for (int i = 0; i < 5; i++)
        {
            if (roundCount > i)
            {
                if (i == equippedGunType)
                {
                    gunIconColored[i].setPosition({1380.f, iconY});
                    window.draw(gunIconColored[i]);
                }
                else
                {
                    gunIconWhite[i].setPosition({1380.f, iconY});
                    window.draw(gunIconWhite[i]);
                }
                iconY -= 78.f;
            }
        }

        window.draw(gunTypeText);
        window.draw(scoreText);
        window.draw(ammoInfo);
        window.draw(roundText);
        window.draw(totalEnemiesRoundText);
        window.draw(enemiesLeftRoundText);
        window.draw(userNameText);
    }

    void getInput(Player& p, Enemy* normal[], Enemy* fast[], Enemy* tank[],
                  Sprite& normalSprite, Sprite& fastSprite, Sprite& tankSprite,
                  Gun* g[5], int& equippedGunType, bool& showTrajectory,
                  sf::Clock& fireRateClock, bool& isFiringSprite, sf::Clock& firingSpriteClock,
                  int roundCount, sf::Sound shootSounds[5], sf::Sound* gunReloadSounds[5][5],
                  sf::Sound& emptyMagSound,
                  sf::RectangleShape& pauseButton, bool& isPaused,
                  sf::RectangleShape& muteButton, bool& isMuted,
                  Game* game);

    void render(sf::Font& font, Sprite& backgroundSprite,
                Player& p, Sprite& activePlayerSprite,
                Enemy* normal[], Enemy* fast[], Enemy* tank[],
                bool showTrajectory, bool showRoundTitle, int score, const string& userName,
                Gun* g, int equippedGunType, int roundCount, int enemiesToSpawnInRound, int enemiesSpawnedInRound,
                Sprite& normalEnemySprite, Sprite& fastEnemySprite, Sprite& tankEnemySprite,
                Sprite gunIconColored[5], Sprite gunIconWhite[5],
                sf::RectangleShape& pauseButton, sf::RectangleShape& pauseBar1, sf::RectangleShape& pauseBar2,
                sf::RectangleShape& muteButton, Text& muteButtonText, bool isMuted,
                bool isPaused, sf::RectangleShape& pauseOverlay, Text& pausedText)
    {
        window.draw(backgroundSprite);

        sf::Vector2f playerCenter = p.getPosition() + sf::Vector2f(50.f, 50.f);
        activePlayerSprite.setPosition(playerCenter);
        activePlayerSprite.setRotation(sf::degrees(p.getRotationDeg()));
        window.draw(activePlayerSprite);

        for (int i = 0; i < 20; i++)
        {
            if (normal[i]->getIsSpawned() && normal[i]->getHp() > 0)
            {
                normalEnemySprite.setPosition(normal[i]->getPosition());
                normalEnemySprite.setColor(sf::Color::White);
                window.draw(normalEnemySprite);

                if (normal[i]->getIsHit())
                {
                    if (normal[i]->getHitElapsedMs() >= 100)
                    {
                        normal[i]->clearHit();
                    }
                    else
                    {
                        normalEnemySprite.setColor(sf::Color(255, 255, 255, 90));
                        window.draw(normalEnemySprite, sf::RenderStates(sf::BlendAdd));
                        normalEnemySprite.setColor(sf::Color::White);
                    }
                }
            }
        }

        for (int i = 0; i < 15; i++)
        {
            if (fast[i]->getIsSpawned() && fast[i]->getHp() > 0)
            {
                fastEnemySprite.setPosition(fast[i]->getPosition());
                fastEnemySprite.setColor(sf::Color::White);
                window.draw(fastEnemySprite);

                if (fast[i]->getIsHit())
                {
                    if (fast[i]->getHitElapsedMs() >= 100)
                    {
                        fast[i]->clearHit();
                    }
                    else
                    {
                        fastEnemySprite.setColor(sf::Color(255, 255, 255, 90));
                        window.draw(fastEnemySprite, sf::RenderStates(sf::BlendAdd));
                        fastEnemySprite.setColor(sf::Color::White);
                    }
                }
            }
        }

        for (int i = 0; i < 15; i++)
        {
            if (tank[i]->getIsSpawned() && tank[i]->getHp() > 0)
            {
                tankEnemySprite.setPosition(tank[i]->getPosition());
                tankEnemySprite.setColor(sf::Color::White);
                window.draw(tankEnemySprite);

                if (tank[i]->getIsHit())
                {
                    if (tank[i]->getHitElapsedMs() >= 100)
                    {
                        tank[i]->clearHit();
                    }
                    else
                    {
                        tankEnemySprite.setColor(sf::Color(255, 255, 255, 90));
                        window.draw(tankEnemySprite, sf::RenderStates(sf::BlendAdd));
                        tankEnemySprite.setColor(sf::Color::White);
                    }
                }
            }
        }

        if (showTrajectory && g->getState())
            p.drawTrajectory(window);

        drawHud(font, score, roundCount, enemiesToSpawnInRound, enemiesSpawnedInRound,
                userName, g, equippedGunType, showRoundTitle, gunIconColored, gunIconWhite);

        if (isPaused)
        {
            window.draw(pauseOverlay);
            window.draw(pausedText);
        }

        muteButtonText.setString(isMuted ? "Unmute" : "Mute");
        muteButtonText.center(muteButton.getPosition());
        window.draw(muteButton);
        window.draw(muteButtonText);

        window.draw(pauseButton);
        window.draw(pauseBar1);
        window.draw(pauseBar2);
    }
};

class Game {
private:
    Window gameWindow;
    sf::Font font;

    sf::SoundBuffer hoverBuf, letsGoBuf, gameOverBuf, mainMenuMusicBuf;
    sf::Sound hoverSound;
    sf::Sound letsGoSound;
    sf::Sound gameOverSound;
    sf::Sound mainMenuMusicSound;

    int gameState = 0; // 0 = menu, 1 = gameplay, 2 = game over
    string userName = "Guest";
    int lastScore = 0;

    int roundCount = 0;
    int enemiesToSpawnInRound = 0;
    int enemiesSpawnedInRound = 0;
    double enemySpawnRateinSeconds = 1.0;
    bool waitingForNextRound = false;

    int normalEnemiesInRound = 0;
    int fastEnemiesInRound = 0;
    int tankEnemiesInRound = 0;

    int normalEnemiesSpawned = 0;
    int fastEnemiesSpawned = 0;
    int tankEnemiesSpawned = 0;

    const sf::Color greenNormal{0, 180, 0};
    const sf::Color greenHover{0, 230, 80};
    const sf::Color redNormal{200, 0, 0};
    const sf::Color redHover{255, 60, 60};

    void setupRound(int x)
    {
        switch (x)
        {
            case 1:
                normalEnemiesInRound = 5;  fastEnemiesInRound = 0;  tankEnemiesInRound = 0;
                enemiesToSpawnInRound = 5;  enemySpawnRateinSeconds = 1;    break;
            case 2:
                normalEnemiesInRound = 8;  fastEnemiesInRound = 2;  tankEnemiesInRound = 0;
                enemiesToSpawnInRound = 10; enemySpawnRateinSeconds = 1;    break;
            case 3:
                normalEnemiesInRound = 10; fastEnemiesInRound = 3;  tankEnemiesInRound = 2;
                enemiesToSpawnInRound = 15; enemySpawnRateinSeconds = 0.75; break;
            case 4:
                normalEnemiesInRound = 10; fastEnemiesInRound = 5;  tankEnemiesInRound = 5;
                enemiesToSpawnInRound = 20; enemySpawnRateinSeconds = 0.75; break;
            case 5:
                normalEnemiesInRound = 10; fastEnemiesInRound = 8;  tankEnemiesInRound = 7;
                enemiesToSpawnInRound = 25; enemySpawnRateinSeconds = 0.5;  break;
            case 6:
                normalEnemiesInRound = 10; fastEnemiesInRound = 10; tankEnemiesInRound = 10;
                enemiesToSpawnInRound = 30; enemySpawnRateinSeconds = 0.5;  break;
            default:
                normalEnemiesInRound = 20; fastEnemiesInRound = 15; tankEnemiesInRound = 15;
                enemiesToSpawnInRound = 50; enemySpawnRateinSeconds = 0.25; break;
        }
    }

    void spawn(Player& p, Enemy* normal[], Enemy* fast[], Enemy* tank[], sf::Clock& spawnClock)
    {
        if (spawnClock.getElapsedTime().asSeconds() < enemySpawnRateinSeconds ||
            enemiesSpawnedInRound >= enemiesToSpawnInRound)
            return;

        int normalFreeIndex = -1, fastFreeIndex = -1, tankFreeIndex = -1;

        for (int i = 0; i < 20; i++)
            if (!normal[i]->getIsSpawned()) { normalFreeIndex = i; break; }

        for (int i = 0; i < 15; i++)
            if (!fast[i]->getIsSpawned()) { fastFreeIndex = i; break; }

        for (int i = 0; i < 15; i++)
            if (!tank[i]->getIsSpawned()) { tankFreeIndex = i; break; }

        int normalLeft = normalEnemiesInRound - normalEnemiesSpawned;
        int fastLeft = fastEnemiesInRound - fastEnemiesSpawned;
        int tankLeft = tankEnemiesInRound - tankEnemiesSpawned;

        int totalLeft = normalLeft + fastLeft + tankLeft;
        if (totalLeft <= 0)
            return;

        int roll = rand() % totalLeft;

        if (roll < normalLeft && normalFreeIndex != -1)
        {
            normal[normalFreeIndex]->spawn(p.getPosition());
            normalEnemiesSpawned++;
        }
        else if (roll < normalLeft + fastLeft && fastFreeIndex != -1)
        {
            fast[fastFreeIndex]->spawn(p.getPosition());
            fastEnemiesSpawned++;
        }
        else if (tankFreeIndex != -1)
        {
            tank[tankFreeIndex]->spawn(p.getPosition());
            tankEnemiesSpawned++;
        }
        else
        {
            return;
        }

        enemiesSpawnedInRound++;
        spawnClock.restart();
    }

    void checkCollision(Player& p, Sprite& activePlayerSprite,
                        Enemy* normal[], Enemy* fast[], Enemy* tank[],
                        Sprite& normalSprite, const SpriteOutline& normalOutline,
                        Sprite& fastSprite, const SpriteOutline& fastOutline,
                        Sprite& tankSprite, const SpriteOutline& tankOutline)
    {
        sf::Vector2f playerCenter = p.getPosition() + sf::Vector2f(50.f, 50.f);
        activePlayerSprite.setPosition(playerCenter);
        activePlayerSprite.setRotation(sf::degrees(p.getRotationDeg()));

        for (int i = 0; i < 20; i++)
        {
            if (normal[i]->getIsSpawned() && normal[i]->getHp() > 0)
            {
                normalSprite.setPosition(normal[i]->getPosition());
                if (activePlayerSprite.pixelsCollide(normalSprite, normalOutline))
                {
                    gameState = 2;
                    return;
                }
            }
        }
        for (int i = 0; i < 15; i++)
        {
            if (fast[i]->getIsSpawned() && fast[i]->getHp() > 0)
            {
                fastSprite.setPosition(fast[i]->getPosition());
                if (activePlayerSprite.pixelsCollide(fastSprite, fastOutline))
                {
                    gameState = 2;
                    return;
                }
            }
        }
        for (int i = 0; i < 15; i++)
        {
            if (tank[i]->getIsSpawned() && tank[i]->getHp() > 0)
            {
                tankSprite.setPosition(tank[i]->getPosition());
                if (activePlayerSprite.pixelsCollide(tankSprite, tankOutline))
                {
                    gameState = 2;
                    return;
                }
            }
        }
    }

    void updateEnemiesAndRound(Player& p, Sprite& activePlayerSprite,
                               Enemy* normal[], Enemy* fast[], Enemy* tank[],
                               Sprite& normalSprite, const SpriteOutline& normalOutline,
                               Sprite& fastSprite, const SpriteOutline& fastOutline,
                               Sprite& tankSprite, const SpriteOutline& tankOutline,
                               sf::Vector2f latestPlayerPosition, float deltaTime, int& score,
                               sf::Clock& spawnClock, sf::Clock& roundGapClock, sf::Clock& roundTitleClock,
                               bool& showRoundTitle, sf::Sound deathSounds[3], sf::Sound& nextRoundSound)
    {
        for (int i = 0; i < 20; i++)
        {
            if (normal[i]->getIsSpawned())
            {
                if (normal[i]->getHp() > 0) normal[i]->moveEnemy(latestPlayerPosition, deltaTime);
                else { normal[i]->kill(); deathSounds[rand() % 3].play(); score++; }
            }
        }
        for (int i = 0; i < 15; i++)
        {
            if (fast[i]->getIsSpawned())
            {
                if (fast[i]->getHp() > 0) fast[i]->moveEnemy(latestPlayerPosition, deltaTime);
                else { fast[i]->kill(); deathSounds[rand() % 3].play(); score++; }
            }
        }
        for (int i = 0; i < 15; i++)
        {
            if (tank[i]->getIsSpawned())
            {
                if (tank[i]->getHp() > 0) tank[i]->moveEnemy(latestPlayerPosition, deltaTime);
                else { tank[i]->kill(); deathSounds[rand() % 3].play(); score++; }
            }
        }

        checkCollision(p, activePlayerSprite, normal, fast, tank,
                       normalSprite, normalOutline, fastSprite, fastOutline, tankSprite, tankOutline);

        int activeEnemies = 0;
        for (int i = 0; i < 20; i++) if (normal[i]->getIsSpawned()) activeEnemies++;
        for (int i = 0; i < 15; i++) if (fast[i]->getIsSpawned()) activeEnemies++;
        for (int i = 0; i < 15; i++) if (tank[i]->getIsSpawned()) activeEnemies++;

        if (enemiesSpawnedInRound == enemiesToSpawnInRound && activeEnemies == 0 && !waitingForNextRound)
        {
            waitingForNextRound = true;
            roundGapClock.restart();
        }

        if (waitingForNextRound && roundGapClock.getElapsedTime().asSeconds() >= 3)
        {
            roundCount++;
            setupRound(roundCount);
            spawnClock.restart();
            normalEnemiesSpawned = 0;
            fastEnemiesSpawned = 0;
            tankEnemiesSpawned = 0;
            enemiesSpawnedInRound = 0;
            waitingForNextRound = false;

            showRoundTitle = true;
            roundTitleClock.restart();
            nextRoundSound.play();
        }
    }

    void saveScoreToLeaderboard(const string& name, int score)
    {
        ofstream outFile("leaderboard.txt", ios::app);
        if (outFile.is_open())
        {
            outFile << name << "\n" << score << "\n";
            outFile.close();
        }
    }

    void loadLeaderboard(string names[100], int scores[100], int& count)
    {
        count = 0;
        ifstream inFile("leaderboard.txt");
        if (!inFile.is_open())
            return;

        string lineName;
        int lineScore;
        while (count < 100 && getline(inFile, lineName) && (inFile >> lineScore))
        {
            inFile.ignore(1000, '\n');
            names[count] = lineName;
            scores[count] = lineScore;
            count++;
        }
        inFile.close();

        for (int i = 0; i < count - 1; i++)
        {
            for (int j = i + 1; j < count; j++)
            {
                if (scores[j] > scores[i])
                {
                    int tempScore = scores[i];
                    scores[i] = scores[j];
                    scores[j] = tempScore;

                    string tempName = names[i];
                    names[i] = names[j];
                    names[j] = tempName;
                }
            }
        }
    }

    void displayLeaderboard(string names[100], int scores[100], int count)
    {
        Text lbTitle(font, "LEADERBOARD");
        lbTitle.setCharacterSize(34);
        lbTitle.setFillColor(sf::Color::Yellow);
        lbTitle.center({1400.f, 320.f});
        gameWindow.draw(lbTitle);

        int limit = count < 5 ? count : 5;
        float y = 380.f;
        for (int i = 0; i < limit; i++)
        {
            Text entry(font, std::to_string(i + 1) + ". " + names[i] + " - " + std::to_string(scores[i]));
            entry.setCharacterSize(24);
            entry.setFillColor(sf::Color::White);
            entry.center({1400.f, y});
            gameWindow.draw(entry);
            y += 42.f;
        }
    }

    void displayMainMenu()
    {
        Text titleText(font, "2D TOP DOWN SHOOTER");
        titleText.setCharacterSize(72);
        titleText.setFillColor(sf::Color::White);
        titleText.center({800.f, 150.f});

        sf::RectangleShape playAsGuestButton({380.f, 200.f});
        playAsGuestButton.setFillColor(greenNormal);
        playAsGuestButton.setOrigin({190.f, 100.f});
        playAsGuestButton.setPosition({590.f, 400.f});

        Text playAsGuestText(font, "Play as Guest");
        playAsGuestText.setCharacterSize(42);
        playAsGuestText.setFillColor(sf::Color::White);
        playAsGuestText.center({590.f, 400.f});

        sf::RectangleShape playAsUserButton({380.f, 200.f});
        playAsUserButton.setFillColor(greenNormal);
        playAsUserButton.setOrigin({190.f, 100.f});
        playAsUserButton.setPosition({1010.f, 400.f});

        Text playAsUserText(font, "Play as User");
        playAsUserText.setCharacterSize(42);
        playAsUserText.setFillColor(sf::Color::White);
        playAsUserText.center({1010.f, 400.f});

        sf::RectangleShape exitButton({800.f, 200.f});
        exitButton.setFillColor(redNormal);
        exitButton.setOrigin({400.f, 100.f});
        exitButton.setPosition({800.f, 700.f});

        Text exitButtonText(font, "Exit");
        exitButtonText.setCharacterSize(72);
        exitButtonText.setFillColor(sf::Color::White);
        exitButtonText.center({800.f, 700.f});

        bool isEnteringName = false;
        string inputName = "";

        sf::RectangleShape nameBox({800.f, 60.f});
        nameBox.setFillColor(sf::Color(40, 40, 40));
        nameBox.setOutlineColor(sf::Color::White);
        nameBox.setOutlineThickness(2.f);
        nameBox.setOrigin({400.f, 30.f});
        nameBox.setPosition({800.f, 550.f});

        Text nameInputText(font, "Enter Username (Press Enter)");
        nameInputText.setCharacterSize(32);
        nameInputText.setFillColor(sf::Color(180, 180, 180));
        nameInputText.center({800.f, 550.f});

        bool guestHovered = false, userHovered = false, exitHovered = false;
        mainMenuMusicSound.play();

        while (gameWindow.isOpen() && gameState == 0)
        {
            while (const std::optional event = gameWindow.pollEvent())
            {
                if (event->is<sf::Event::Closed>())
                    gameWindow.close();

                if (const auto* resized = event->getIf<sf::Event::Resized>())
                {
                    gameWindow.updateView(resized->size);
                    gameWindow.applyView();
                }
                if (const auto* key = event->getIf<sf::Event::KeyPressed>())
                {
                    if (key->code == sf::Keyboard::Key::F11)
                        gameWindow.toggleFullscreen();
                    else if (key->code == sf::Keyboard::Key::Escape && isEnteringName)
                        isEnteringName = false;
                }
                if (isEnteringName)
                {
                    if (const auto* textEntered = event->getIf<sf::Event::TextEntered>())
                    {
                        char32_t c = textEntered->unicode;
                        if (c == 8)
                        {
                            if (!inputName.empty())
                                inputName.pop_back();
                        }
                        else if (c == 13)
                        {
                            if (!inputName.empty())
                            {
                                userName = inputName;
                                isEnteringName = false;
                                letsGoSound.play();
                                mainMenuMusicSound.stop();
                                gameState = 1;
                            }
                        }
                        else if (c >= 32 && c < 127 && inputName.size() < 16)
                        {
                            inputName += (char)c;
                        }

                        if (inputName.empty())
                        {
                            nameInputText.setString("Enter Username (Press Enter)");
                            nameInputText.setFillColor(sf::Color(180, 180, 180));
                        }
                        else
                        {
                            nameInputText.setString(inputName);
                            nameInputText.setFillColor(sf::Color::White);
                        }
                        nameInputText.center({800.f, 550.f});
                    }
                }
                if (const auto* mouseBtn = event->getIf<sf::Event::MouseButtonPressed>())
                {
                    sf::Vector2f mousePosF = gameWindow.getMouseCoords();
                    if (mouseBtn->button == sf::Mouse::Button::Left)
                    {
                        if (playAsGuestButton.getGlobalBounds().contains(mousePosF))
                        {
                            userName = "Guest";
                            isEnteringName = false;
                            letsGoSound.play();
                            mainMenuMusicSound.stop();
                            gameState = 1;
                        }
                        else if (playAsUserButton.getGlobalBounds().contains(mousePosF))
                        {
                            isEnteringName = true;
                            inputName = "";
                            nameInputText.setString("Enter Username (Press Enter)");
                            nameInputText.setFillColor(sf::Color(180, 180, 180));
                            nameInputText.center({800.f, 550.f});
                        }
                        else if (exitButton.getGlobalBounds().contains(mousePosF))
                        {
                            gameWindow.close();
                        }
                    }
                }
            }

            sf::Vector2f hoverMousePos = gameWindow.getMouseCoords();
            updateButtonHover(playAsGuestButton, hoverMousePos, greenNormal, greenHover, guestHovered, hoverSound);
            updateButtonHover(playAsUserButton, hoverMousePos, greenNormal, greenHover, userHovered, hoverSound);
            updateButtonHover(exitButton, hoverMousePos, redNormal, redHover, exitHovered, hoverSound);

            gameWindow.clear(sf::Color::Black);
            gameWindow.applyView();
            gameWindow.draw(titleText);
            gameWindow.draw(playAsGuestButton);
            gameWindow.draw(playAsGuestText);
            gameWindow.draw(playAsUserButton);
            gameWindow.draw(playAsUserText);
            if (isEnteringName)
            {
                gameWindow.draw(nameBox);
                gameWindow.draw(nameInputText);
            }
            gameWindow.draw(exitButton);
            gameWindow.draw(exitButtonText);
            gameWindow.display();
        }
        mainMenuMusicSound.stop();
    }

    int displayGameplay()
    {
        Gun pistolObj(20, 13, 13, 300, 3, 0);
        Gun smgObj(25, 30, 30, 75, 3, 0);
        Gun rifleObj(34, 30, 30, 125, 3, 0);
        Gun dmrObj(50, 10, 10, 500, 4, 0);
        Gun srObj(200, 5, 5, 1500, 5, 0);

        Gun *Pistol = &pistolObj;
        Gun *SMG = &smgObj;
        Gun *Rifle = &rifleObj;
        Gun *DMR = &dmrObj;
        Gun *SR = &srObj;

        Gun *g[5] = { Pistol, SMG, Rifle, DMR, SR };

        int equippedGunType = 0;

        Player playerObj;
        Person *playerBase = &playerObj;
        playerBase->setPosition({750.f, 400.f});

        Sprite backgroundSprite("Background.png");
        if (!backgroundSprite.isLoaded()) return -1;
        backgroundSprite.scaleToSize(1600.f, 900.f);

        sf::SoundBuffer pistolShootBuf, pistolR1Buf, pistolR2Buf, pistolR3Buf;
        sf::SoundBuffer smgShootBuf, smgR1Buf, smgR2Buf, smgR3Buf;
        sf::SoundBuffer rifleShootBuf, rifleR1Buf, rifleR2Buf, rifleR3Buf;
        sf::SoundBuffer dmrShootBuf, dmrR1Buf, dmrR2Buf, dmrR3Buf, dmrR4Buf;
        sf::SoundBuffer srShootBuf, srR1Buf, srR2Buf, srR3Buf, srR4Buf, srR5Buf;
        sf::SoundBuffer die1Buf, die2Buf, die3Buf;
        sf::SoundBuffer walkBuf, nextRoundBuf, emptyMagBuf;

        if (!pistolShootBuf.loadFromFile("deagle-1.wav")) return -1;
        if (!pistolR1Buf.loadFromFile("clipout1.wav")) return -1;
        if (!pistolR2Buf.loadFromFile("de_clipin.wav")) return -1;
        if (!pistolR3Buf.loadFromFile("clipin1.wav")) return -1;

        if (!smgShootBuf.loadFromFile("mac10-1.wav")) return -1;
        if (!smgR1Buf.loadFromFile("mac10_clipout.wav")) return -1;
        if (!smgR2Buf.loadFromFile("mac10_boltpull.wav")) return -1;
        if (!smgR3Buf.loadFromFile("mac10_clipin.wav")) return -1;

        if (!rifleShootBuf.loadFromFile("ak47-2.wav")) return -1;
        if (!rifleR1Buf.loadFromFile("ak47_clipout.wav")) return -1;
        if (!rifleR2Buf.loadFromFile("ak47_clipin.wav")) return -1;
        if (!rifleR3Buf.loadFromFile("ak47_boltpull.wav")) return -1;

        if (!dmrShootBuf.loadFromFile("g3sg1-1.wav")) return -1;
        if (!dmrR1Buf.loadFromFile("g3sg1_slide.wav")) return -1;
        if (!dmrR2Buf.loadFromFile("g3sg1_clipin.wav")) return -1;
        if (!dmrR3Buf.loadFromFile("galil_clipin.wav")) return -1;
        if (!dmrR4Buf.loadFromFile("galil_boltpull.wav")) return -1;

        if (!srShootBuf.loadFromFile("awp1.wav")) return -1;
        if (!srR1Buf.loadFromFile("boltdown.wav")) return -1;
        if (!srR2Buf.loadFromFile("awp_clipout.wav")) return -1;
        if (!srR3Buf.loadFromFile("awp_clipin.wav")) return -1;
        if (!srR4Buf.loadFromFile("awp_deploy.wav")) return -1;
        if (!srR5Buf.loadFromFile("boltpull1.wav")) return -1;

        if (!die1Buf.loadFromFile("die1.wav")) return -1;
        if (!die2Buf.loadFromFile("die2.wav")) return -1;
        if (!die3Buf.loadFromFile("die3.wav")) return -1;

        if (!walkBuf.loadFromFile("pl_step1.wav")) return -1;
        if (!nextRoundBuf.loadFromFile("nextRound.wav")) return -1;
        if (!emptyMagBuf.loadFromFile("emptyMagClick.mp3")) return -1;

        sf::Sound shootSounds[5] = {
            sf::Sound(pistolShootBuf),
            sf::Sound(smgShootBuf),
            sf::Sound(rifleShootBuf),
            sf::Sound(dmrShootBuf),
            sf::Sound(srShootBuf)
        };
        for (int i = 0; i < 5; i++)
            shootSounds[i].setVolume(30);

        sf::Sound pistolR1Snd(pistolR1Buf), pistolR2Snd(pistolR2Buf), pistolR3Snd(pistolR3Buf);
        sf::Sound smgR1Snd(smgR1Buf), smgR2Snd(smgR2Buf), smgR3Snd(smgR3Buf);
        sf::Sound rifleR1Snd(rifleR1Buf), rifleR2Snd(rifleR2Buf), rifleR3Snd(rifleR3Buf);
        sf::Sound dmrR1Snd(dmrR1Buf), dmrR2Snd(dmrR2Buf), dmrR3Snd(dmrR3Buf), dmrR4Snd(dmrR4Buf);
        sf::Sound srR1Snd(srR1Buf), srR2Snd(srR2Buf), srR3Snd(srR3Buf), srR4Snd(srR4Buf), srR5Snd(srR5Buf);

        sf::Sound* gunReloadSounds[5][5] = {
            { &pistolR1Snd, &pistolR2Snd, &pistolR3Snd, nullptr,    nullptr   },
            { &smgR1Snd,    &smgR2Snd,    &smgR3Snd,    nullptr,    nullptr   },
            { &rifleR1Snd,  &rifleR2Snd,  &rifleR3Snd,  nullptr,    nullptr   },
            { &dmrR1Snd,    &dmrR2Snd,    &dmrR3Snd,    &dmrR4Snd,  nullptr   },
            { &srR1Snd,     &srR2Snd,     &srR3Snd,     &srR4Snd,   &srR5Snd  }
        };

        sf::Sound deathSounds[3] = { sf::Sound(die1Buf), sf::Sound(die2Buf), sf::Sound(die3Buf) };
        sf::Sound walkSound(walkBuf);
        walkSound.setVolume(50);
        sf::Sound nextRoundSound(nextRoundBuf);
        sf::Sound emptyMagSound(emptyMagBuf);

        bool isPaused = false;
        bool isMuted = false;
        bool pauseHovered = false;
        bool muteHovered = false;

        sf::RectangleShape pauseButton({55.f, 45.f});
        pauseButton.setFillColor(sf::Color(60, 60, 60));
        pauseButton.setOrigin({27.5f, 22.5f});
        pauseButton.setPosition({1552.5f, 85.f});

        sf::RectangleShape pauseBar1({8.f, 26.f});
        pauseBar1.setFillColor(sf::Color::White);
        pauseBar1.setOrigin({4.f, 13.f});
        pauseBar1.setPosition({1544.5f, 85.f});

        sf::RectangleShape pauseBar2({8.f, 26.f});
        pauseBar2.setFillColor(sf::Color::White);
        pauseBar2.setOrigin({4.f, 13.f});
        pauseBar2.setPosition({1560.5f, 85.f});

        sf::RectangleShape muteButton({95.f, 45.f});
        muteButton.setFillColor(sf::Color(60, 60, 60));
        muteButton.setOrigin({47.5f, 22.5f});
        muteButton.setPosition({1467.5f, 85.f});

        Text muteButtonText(font, "Mute");
        muteButtonText.setCharacterSize(20);
        muteButtonText.setFillColor(sf::Color::White);
        muteButtonText.center(muteButton.getPosition());

        sf::RectangleShape pauseOverlay({1600.f, 900.f});
        pauseOverlay.setFillColor(sf::Color(0, 0, 0, 140));

        Text pausedText(font, "PAUSED");
        pausedText.setCharacterSize(96);
        pausedText.setFillColor(sf::Color::White);
        pausedText.center({800.f, 450.f});

        Sprite playerIdleSprites[5] = {
            Sprite("playerPistol.png"),
            Sprite("playerSMG.png"),
            Sprite("playerRifle.png"),
            Sprite("playerDMR.png"),
            Sprite("playerSR.png")
        };
        Sprite playerFiringSprites[5] = {
            Sprite("playerPistolFiring.png"),
            Sprite("playerSMGFiring.png"),
            Sprite("playerRifleFiring.png"),
            Sprite("playerDMR.png"),
            Sprite("playerSRFiring.png")
        };
        for (int i = 0; i < 5; i++)
        {
            if (!playerIdleSprites[i].isLoaded() || !playerFiringSprites[i].isLoaded())
                return -1;
            playerIdleSprites[i].centerOrigin();
            playerIdleSprites[i].scaleToSize(100.f, 100.f);
            playerFiringSprites[i].centerOrigin();
            playerFiringSprites[i].scaleToSize(100.f, 100.f);
        }

        Sprite gunIconColored[5] = {
            Sprite("Pistol.png"),
            Sprite("SMG.png"),
            Sprite("Rifle.png"),
            Sprite("DMR.png"),
            Sprite("SR.png")
        };
        Sprite gunIconWhite[5] = {
            Sprite("PistolSilhouette.png"),
            Sprite("SMGSilhouette.png"),
            Sprite("RifleSilhouette.png"),
            Sprite("DMRSilhouette.png"),
            Sprite("SRSilhouette.png")
        };
        for (int i = 0; i < 5; i++)
        {
            if (!gunIconColored[i].isLoaded() || !gunIconWhite[i].isLoaded())
                return -1;
        }

        gunIconColored[0].centerOrigin(); gunIconColored[0].scaleToSize(80.f, 70.f);
        gunIconWhite[0].centerOrigin();   gunIconWhite[0].scaleToSize(80.f, 70.f);

        gunIconColored[1].centerOrigin(); gunIconColored[1].scaleToSize(80.f, 70.f);
        gunIconWhite[1].centerOrigin();   gunIconWhite[1].scaleToSize(80.f, 70.f);

        gunIconColored[2].centerOrigin(); gunIconColored[2].scaleToSize(180.f, 50.f);
        gunIconWhite[2].centerOrigin();   gunIconWhite[2].scaleToSize(180.f, 50.f);

        gunIconColored[3].centerOrigin(); gunIconColored[3].scaleToSize(230.f, 60.f);
        gunIconWhite[3].centerOrigin();   gunIconWhite[3].scaleToSize(230.f, 60.f);

        gunIconColored[4].centerOrigin(); gunIconColored[4].scaleToSize(280.f, 40.f);
        gunIconWhite[4].centerOrigin();   gunIconWhite[4].scaleToSize(280.f, 40.f);

        Sprite normalEnemySprite("normalEnemy.png");
        Sprite fastEnemySprite("fastEnemy.png");
        Sprite tankEnemySprite("tankEnemy.png");
        if (!normalEnemySprite.isLoaded() || !fastEnemySprite.isLoaded() || !tankEnemySprite.isLoaded())
            return -1;

        SpriteOutline normalEnemyOutline, fastEnemyOutline, tankEnemyOutline;
        normalEnemyOutline.buildFromImage(normalEnemySprite.getImage());
        fastEnemyOutline.buildFromImage(fastEnemySprite.getImage());
        tankEnemyOutline.buildFromImage(tankEnemySprite.getImage());

        normalEnemySprite.scaleToSize(75.f, 75.f);
        fastEnemySprite.scaleToSize(50.f, 50.f);
        tankEnemySprite.scaleToSize(100.f, 100.f);

        NormalEnemy normalObjs[20];
        FastEnemy fastObjs[15];
        TankEnemy tankObjs[15];

        Enemy* normal[20];
        Enemy* fast[15];
        Enemy* tank[15];
        for (int i = 0; i < 20; i++) normal[i] = &normalObjs[i];
        for (int i = 0; i < 15; i++) fast[i] = &fastObjs[i];
        for (int i = 0; i < 15; i++) tank[i] = &tankObjs[i];

        bool showTrajectory = false;
        bool isFiringSprite = false;
        int score = 0;

        sf::Clock spawnClock, deltaClock, fireRateClock, firingSpriteClock;
        sf::Clock walkSoundClock, roundGapClock, roundTitleClock;

        roundCount = 1;
        setupRound(roundCount);
        enemiesSpawnedInRound = 0;
        normalEnemiesSpawned = 0;
        fastEnemiesSpawned = 0;
        tankEnemiesSpawned = 0;
        waitingForNextRound = false;

        bool showRoundTitle = true;
        roundTitleClock.restart();
        nextRoundSound.play();

        while (gameWindow.isOpen() && gameState == 1)
        {
            float deltaTime = deltaClock.restart().asSeconds();

            gameWindow.getInput(
                playerObj, normal, fast, tank,
                normalEnemySprite, fastEnemySprite, tankEnemySprite,
                g, equippedGunType, showTrajectory,
                fireRateClock, isFiringSprite, firingSpriteClock,
                roundCount, shootSounds, gunReloadSounds, emptyMagSound,
                pauseButton, isPaused, muteButton, isMuted,
                this);

            sf::Vector2f hoverMousePos = gameWindow.getMouseCoords();
            updateButtonHover(pauseButton, hoverMousePos, sf::Color(60, 60, 60), sf::Color(110, 110, 110), pauseHovered, hoverSound);
            updateButtonHover(muteButton, hoverMousePos, sf::Color(60, 60, 60), sf::Color(110, 110, 110), muteHovered, hoverSound);

            if (!isPaused)
            {
                playerObj.movePlayer(deltaTime, walkSound, walkSoundClock);

                if (isFiringSprite && firingSpriteClock.getElapsedTime().asMilliseconds() >= 75)
                    isFiringSprite = false;

                if (showRoundTitle && roundTitleClock.getElapsedTime().asSeconds() >= 2.f)
                    showRoundTitle = false;
            }

            sf::Vector2f latestPlayerPosition = playerObj.getPosition();
            Sprite& activePlayerSprite = isFiringSprite ? playerFiringSprites[equippedGunType] : playerIdleSprites[equippedGunType];

            gameWindow.clear(sf::Color::Black);
            gameWindow.applyView();

            if (!isPaused)
            {
                spawn(playerObj, normal, fast, tank, spawnClock);
                updateEnemiesAndRound(playerObj, activePlayerSprite,
                                      normal, fast, tank,
                                      normalEnemySprite, normalEnemyOutline,
                                      fastEnemySprite, fastEnemyOutline,
                                      tankEnemySprite, tankEnemyOutline,
                                      latestPlayerPosition, deltaTime, score,
                                      spawnClock, roundGapClock, roundTitleClock,
                                      showRoundTitle, deathSounds, nextRoundSound);
            }

            gameWindow.render(font, backgroundSprite, playerObj, activePlayerSprite, normal, fast, tank,
                              showTrajectory, showRoundTitle, score, userName,
                              g[equippedGunType], equippedGunType, roundCount,
                              enemiesToSpawnInRound, enemiesSpawnedInRound,
                              normalEnemySprite, fastEnemySprite, tankEnemySprite,
                              gunIconColored, gunIconWhite,
                              pauseButton, pauseBar1, pauseBar2,
                              muteButton, muteButtonText, isMuted,
                              isPaused, pauseOverlay, pausedText);
            gameWindow.display();
        }

        lastScore = score;
        if (gameState == 2)
            saveScoreToLeaderboard(userName, lastScore);

        return 0;
    }

    void displayGameOverMenu()
    {
        gameOverSound.play();

        string lbNames[100];
        int lbScores[100];
        int lbCount = 0;
        loadLeaderboard(lbNames, lbScores, lbCount);

        Text gameOverText(font, "GAME OVER!");
        gameOverText.setCharacterSize(72);
        gameOverText.setFillColor(sf::Color::Red);
        gameOverText.center({800.f, 150.f});

        sf::RectangleShape playAgainButton({800.f, 200.f});
        playAgainButton.setFillColor(greenNormal);
        playAgainButton.setOrigin({400.f, 100.f});
        playAgainButton.setPosition({800.f, 400.f});

        Text playAgainButtonText(font, "Play Again");
        playAgainButtonText.setCharacterSize(72);
        playAgainButtonText.setFillColor(sf::Color::White);
        playAgainButtonText.center({800.f, 400.f});

        sf::RectangleShape exitButton({800.f, 200.f});
        exitButton.setFillColor(redNormal);
        exitButton.setOrigin({400.f, 100.f});
        exitButton.setPosition({800.f, 700.f});

        Text exitButtonText(font, "Exit");
        exitButtonText.setCharacterSize(72);
        exitButtonText.setFillColor(sf::Color::White);
        exitButtonText.center({800.f, 700.f});

        bool playAgainHovered = false, exitHovered = false;

        while (gameWindow.isOpen() && gameState == 2)
        {
            while (const std::optional event = gameWindow.pollEvent())
            {
                if (event->is<sf::Event::Closed>())
                    gameWindow.close();

                if (const auto* resized = event->getIf<sf::Event::Resized>())
                {
                    gameWindow.updateView(resized->size);
                    gameWindow.applyView();
                }
                if (const auto* key = event->getIf<sf::Event::KeyPressed>())
                {
                    if (key->code == sf::Keyboard::Key::F11)
                        gameWindow.toggleFullscreen();
                }
                if (const auto* mouseBtn = event->getIf<sf::Event::MouseButtonPressed>())
                {
                    sf::Vector2f mousePosF = gameWindow.getMouseCoords();
                    if (mouseBtn->button == sf::Mouse::Button::Left)
                    {
                        if (playAgainButton.getGlobalBounds().contains(mousePosF))
                        {
                            letsGoSound.play();
                            gameState = 1;
                        }
                        else if (exitButton.getGlobalBounds().contains(mousePosF))
                        {
                            gameWindow.close();
                        }
                    }
                }
            }

            sf::Vector2f hoverMousePos = gameWindow.getMouseCoords();
            updateButtonHover(playAgainButton, hoverMousePos, greenNormal, greenHover, playAgainHovered, hoverSound);
            updateButtonHover(exitButton, hoverMousePos, redNormal, redHover, exitHovered, hoverSound);

            gameWindow.applyView();
            gameWindow.draw(gameOverText);
            gameWindow.draw(playAgainButton);
            gameWindow.draw(playAgainButtonText);
            gameWindow.draw(exitButton);
            gameWindow.draw(exitButtonText);
            displayLeaderboard(lbNames, lbScores, lbCount);
            gameWindow.display();
        }
    }

public:
    Game()
        : hoverSound(hoverBuf),
          letsGoSound(letsGoBuf),
          gameOverSound(gameOverBuf),
          mainMenuMusicSound(mainMenuMusicBuf) {}

    bool init()
    {
        if (!font.openFromFile("Minecraft.ttf")) return false;
        if (!hoverBuf.loadFromFile("hover.wav")) return false;
        if (!letsGoBuf.loadFromFile("letsgo.wav")) return false;
        if (!gameOverBuf.loadFromFile("gameOverSound.mp3")) return false;
        if (!mainMenuMusicBuf.loadFromFile("MainMenuMusic.wav")) return false;

        hoverSound.setVolume(10);
        letsGoSound.setVolume(30);
        gameOverSound.setVolume(80);
        mainMenuMusicSound.setLooping(true);
        mainMenuMusicSound.setVolume(200);
        return true;
    }

    int run()
    {
        while (gameWindow.isOpen())
        {
            switch (gameState)
            {
                case 0:
                    displayMainMenu();
                    break;
                case 1:
                    if (displayGameplay() == -1)
                        return -1;
                    break;
                case 2:
                    displayGameOverMenu();
                    break;
            }
        }
        return 0;
    }
    
    
    void shoot(Player& p, Enemy* normal[], Enemy* fast[], Enemy* tank[],
               Sprite& normalSprite, Sprite& fastSprite, Sprite& tankSprite,
               Gun* g, sf::Clock& fireRateClock,
               bool& isFiringSprite, sf::Clock& firingSpriteClock,
               sf::Sound& shootSound, sf::Sound* reloadSounds[5])
    {
        fireRateClock.restart();
        if (!g->getState() || g->getMagAmmo() <= 0)
            return;

        shootSound.play();
        isFiringSprite = true;
        firingSpriteClock.restart();

        g->decreaseAmmo();
        if (g->getMagAmmo() == 0)
        {
            g->setState(false);
            g->reload(reloadSounds);
        }

        sf::Vector2f start = p.getTrajectoryStart();
        sf::Vector2f end = p.getTrajectoryEnd();

        for (int i = 0; i < 20; i++)
        {
            if (normal[i]->getIsSpawned() && normal[i]->getHp() > 0)
            {
                normalSprite.setPosition(normal[i]->getPosition());
                for (float interval = 0.0f; interval <= 1.f; interval += 0.0001f)
                {
                    sf::Vector2f point = start + (end - start) * interval;
                    if (normalSprite.containsPoint(point))
                    {
                        normal[i]->reduceHealth(g->getBaseDamage());
                        return;
                    }
                }
            }
        }
        for (int i = 0; i < 15; i++)
        {
            if (fast[i]->getIsSpawned() && fast[i]->getHp() > 0)
            {
                fastSprite.setPosition(fast[i]->getPosition());
                for (float interval = 0.0f; interval <= 1.f; interval += 0.0001f)
                {
                    sf::Vector2f point = start + (end - start) * interval;
                    if (fastSprite.containsPoint(point))
                    {
                        fast[i]->reduceHealth(g->getBaseDamage());
                        return;
                    }
                }
            }
        }
        for (int i = 0; i < 15; i++)
        {
            if (tank[i]->getIsSpawned() && tank[i]->getHp() > 0)
            {
                tankSprite.setPosition(tank[i]->getPosition());
                for (float interval = 0.0f; interval <= 1.f; interval += 0.0001f)
                {
                    sf::Vector2f point = start + (end - start) * interval;
                    if (tankSprite.containsPoint(point))
                    {
                        tank[i]->reduceHealth(g->getBaseDamage());
                        return;
                    }
                }
            }
        }
    }

};

void Window::getInput(Player& p, Enemy* normal[], Enemy* fast[], Enemy* tank[],
                      Sprite& normalSprite, Sprite& fastSprite, Sprite& tankSprite,
                      Gun* g[5], int& equippedGunType, bool& showTrajectory,
                      sf::Clock& fireRateClock, bool& isFiringSprite, sf::Clock& firingSpriteClock,
                      int roundCount, sf::Sound shootSounds[5], sf::Sound* gunReloadSounds[5][5],
                      sf::Sound& emptyMagSound,
                      sf::RectangleShape& pauseButton, bool& isPaused,
                      sf::RectangleShape& muteButton, bool& isMuted,
                      Game* game)
{
    while (const std::optional event = window.pollEvent())
    {
        if (event->is<sf::Event::Closed>())
            window.close();

        if (const auto* resized = event->getIf<sf::Event::Resized>())
        {
            updateView(resized->size);
            window.setView(view);
        }

        if (const auto* mouseBtn = event->getIf<sf::Event::MouseButtonPressed>())
        {
            if (mouseBtn->button == sf::Mouse::Button::Left)
            {
                sf::Vector2f mousePosF = getMouseCoords();
                if (pauseButton.getGlobalBounds().contains(mousePosF))
                {
                    isPaused = !isPaused;
                }
                else if (muteButton.getGlobalBounds().contains(mousePosF))
                {
                    isMuted = !isMuted;
                    sf::Listener::setGlobalVolume(isMuted ? 0.f : 100.f);
                }
                else if (!isPaused && (!g[equippedGunType]->getState() || g[equippedGunType]->getMagAmmo() <= 0))
                {
                    emptyMagSound.play();
                }
            }
            if (!isPaused && mouseBtn->button == sf::Mouse::Button::Right)
                showTrajectory = true;
        }

        if (event->is<sf::Event::MouseButtonReleased>())
        {
            if (event->getIf<sf::Event::MouseButtonReleased>()->button == sf::Mouse::Button::Right)
                showTrajectory = false;
        }

        if (const auto* key = event->getIf<sf::Event::KeyPressed>())
        {
            if (key->code == sf::Keyboard::Key::F11)
                toggleFullscreen();

            if (!isPaused && key->code == sf::Keyboard::Key::R)
            {
                if (g[equippedGunType]->getMagAmmo() != g[equippedGunType]->getMagCapacity())
                {
                    g[equippedGunType]->setState(false);
                    g[equippedGunType]->reload(gunReloadSounds[equippedGunType]);
                }
            }
            if (!isPaused && key->code == sf::Keyboard::Key::Num1) equippedGunType = 0;
            if (!isPaused && key->code == sf::Keyboard::Key::Num2 && roundCount > 1) equippedGunType = 1;
            if (!isPaused && key->code == sf::Keyboard::Key::Num3 && roundCount > 2) equippedGunType = 2;
            if (!isPaused && key->code == sf::Keyboard::Key::Num4 && roundCount > 3) equippedGunType = 3;
            if (!isPaused && key->code == sf::Keyboard::Key::Num5 && roundCount > 4) equippedGunType = 4;
        }
    }

    if (isPaused)
        return;

    sf::Vector2f mousePosF = getMouseCoords();
    sf::Vector2f playerCenter = p.getPosition() + sf::Vector2f(50.f, 50.f);

    sf::Vector2f aimDir = mousePosF - playerCenter;
    p.setRotationDeg(std::atan2(aimDir.y, aimDir.x) * 180.f / 3.14159265f + 90.f);

    bool overTopRightButton = pauseButton.getGlobalBounds().contains(mousePosF) ||
                              muteButton.getGlobalBounds().contains(mousePosF);

    if (sf::Mouse::isButtonPressed(sf::Mouse::Button::Left) &&
        !overTopRightButton &&
        fireRateClock.getElapsedTime().asMilliseconds() >= g[equippedGunType]->getFireRateInMS())
    {
        p.setTrajectory(playerCenter, mousePosF);
        game->shoot(p, normal, fast, tank,
                         normalSprite, fastSprite, tankSprite,
                         g[equippedGunType], fireRateClock,
                         isFiringSprite, firingSpriteClock,
                         shootSounds[equippedGunType], gunReloadSounds[equippedGunType]);
    }

    if (sf::Mouse::isButtonPressed(sf::Mouse::Button::Right))
        p.setTrajectory(playerCenter, mousePosF);
}

int main()
{
    srand((unsigned int)time(0));

    Game game;
    if (!game.init())
        return -1;

    return game.run();
}