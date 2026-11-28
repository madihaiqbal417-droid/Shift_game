#include <SFML/Audio.hpp>
#include <SFML/Graphics.hpp>
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <iostream>
#include <random>
#include <string>
#include <vector>

enum class GameState { Title, Playing, Won };

struct Obstacle
{
    sf::RectangleShape shape;
    bool inTopWorld;
    bool deadly;
    int  gateId = -1;     // -1 = normal obstacle, 0 or more = a gate
    bool open = false;    // an open gate is ignored by everything
};

struct Switch
{
    sf::RectangleShape pad;
    bool inTopWorld;
    int  id;              // opens the gate with the same id
    bool pressed;
};

struct Monster
{
    sf::RectangleShape body;   // invisible: used for position and collisions
    float minX;       // leftmost position of the monster's left edge
    float maxX;       // rightmost position of the monster's left edge
    float speed;      // pixels per second
    float direction;  // +1 = moving right, -1 = moving left
};

struct Particle
{
    sf::RectangleShape shape;
    sf::Vector2f velocity;
    float lifetime;   // remaining time in seconds
    float maxLife;    // total time in seconds
};

struct Cloud
{
    sf::Sprite sprite;
    float speed;      // pixels per second, drifting to the right
};

int main()
{
    const float windowWidth = 800.f;
    const float windowHeight = 600.f;
    const float playerSize = 40.f;
    const float monsterSize = 36.f;

    sf::RenderWindow window(
        sf::VideoMode({800, 600}),
        "SHIFT - Two Realities"
    );
    window.setKeyRepeatEnabled(false);  // one Shift press = one swap
    window.setFramerateLimit(60);       // same jump height on every computer

    // Random number generator for particles
    std::mt19937 rng(std::random_device{}());
    auto randomFloat = [&](float min, float max) {
        return std::uniform_real_distribution<float>(min, max)(rng);
    };

    // Particles and visual effects
    std::vector<Particle> particles;

    auto emitParticles = [&](sf::Vector2f pos, sf::Color color, int count, float speed) {
        for (int i = 0; i < count; ++i) {
            Particle p;
            float size = randomFloat(4.f, 8.f);
            p.shape.setSize({size, size});
            p.shape.setPosition(pos);
            p.shape.setFillColor(color);

            float angle = randomFloat(0.f, 2.f * 3.14159f);
            float s = randomFloat(speed * 0.5f, speed * 1.5f);
            p.velocity = {std::cos(angle) * s, std::sin(angle) * s};

            p.maxLife = randomFloat(0.4f, 0.8f);
            p.lifetime = p.maxLife;
            particles.push_back(p);
        }
    };

    // Font (must stay alive as long as any text uses it)
    sf::Font font;
    if (!font.openFromFile("assets/PressStart2P-Regular.ttf"))
    {
        std::cerr << "Could not load assets/PressStart2P-Regular.ttf\n";
        return 1;
    }

    // Textures (must stay alive as long as any sprite or shape uses them)
    sf::Texture playerTexture;
    sf::Texture monsterTexture;
    sf::Texture cloudBigTexture;
    sf::Texture cloudSmallTexture;
    sf::Texture platformTexture;
    sf::Texture brickLightTexture;
    sf::Texture brickDarkTexture;
    sf::Texture doorTexture;

    if (!playerTexture.loadFromFile("assets/player.png") ||
        !monsterTexture.loadFromFile("assets/monster.png") ||
        !cloudBigTexture.loadFromFile("assets/cloud_big.png") ||
        !cloudSmallTexture.loadFromFile("assets/cloud_small.png") ||
        !platformTexture.loadFromFile("assets/platform.png") ||
        !brickLightTexture.loadFromFile("assets/brick_light.png") ||
        !brickDarkTexture.loadFromFile("assets/brick_dark.png") ||
        !doorTexture.loadFromFile("assets/door.png"))
    {
        std::cerr << "Could not load an image from the assets folder "
                     "(player, monster, cloud_big, cloud_small, platform, "
                     "brick_light, brick_dark, door - all .png)\n";
        return 1;
    }

    // These tiles repeat to fill a larger shape
    platformTexture.setRepeated(true);
    brickLightTexture.setRepeated(true);
    brickDarkTexture.setRepeated(true);

    // Sprites for the player and the monsters (origin = center, so flips stay in place)
    sf::Sprite playerSprite(playerTexture);
    playerSprite.setOrigin({playerSize / 2.f, playerSize / 2.f});

    sf::Sprite monsterSprite(monsterTexture);
    monsterSprite.setOrigin({monsterSize / 2.f, monsterSize / 2.f});

    float facing = 1.f;   // +1 = looking right, -1 = looking left

    // Sound effects (buffers must stay alive as long as their sounds)
    sf::SoundBuffer jumpBuffer;
    sf::SoundBuffer shiftBuffer;
    sf::SoundBuffer deathBuffer;
    sf::SoundBuffer winBuffer;

    if (!jumpBuffer.loadFromFile("assets/jump.wav"))
        std::cout << "Failed: jump.wav\n";
    else
        std::cout << "Loaded: jump.wav\n";

    if (!shiftBuffer.loadFromFile("assets/shift.wav"))
        std::cout << "Failed: shift.wav\n";
    else
        std::cout << "Loaded: shift.wav\n";

    if (!deathBuffer.loadFromFile("assets/death.wav"))
        std::cout << "Failed: death.wav\n";
    else
        std::cout << "Loaded: death.wav\n";

    if (!winBuffer.loadFromFile("assets/win.wav"))
        std::cout << "Failed: win.wav\n";
    else
        std::cout << "Loaded: win.wav\n";

    sf::Sound jumpSound(jumpBuffer);
    sf::Sound shiftSound(shiftBuffer);
    sf::Sound deathSound(deathBuffer);
    sf::Sound winSound(winBuffer);

    jumpSound.setVolume(30.f);
    shiftSound.setVolume(30.f);
    deathSound.setVolume(30.f);
    winSound.setVolume(40.f);

    // Music: two loops play at the same time and we crossfade between them
    sf::Music calmMusic;
    sf::Music nightmareMusic;

    if (!calmMusic.openFromFile("assets/music_calm.wav"))
        std::cout << "Failed: music_calm.wav\n";
    if (!nightmareMusic.openFromFile("assets/music_nightmare.wav"))
        std::cout << "Failed: music_nightmare.wav\n";

    calmMusic.setLooping(true);
    nightmareMusic.setLooping(true);

    const float musicVolume = 90.f;   // 0 to 100
    float musicMix = 0.f;             // 0 = calm only, 1 = nightmare only

    // Middle platform (centered, so the two worlds mirror each other).
    // It is drawn with a tiled texture: grass on top, a dark underside below.
    const float midY = windowHeight / 2.f;
    const float midThickness = 20.f;
    const float platformTop = midY - midThickness / 2.f;     // 290
    const float platformBottom = midY + midThickness / 2.f;  // 310

    sf::RectangleShape middle({windowWidth, midThickness});
    middle.setPosition({0.f, platformTop});
    middle.setTexture(&platformTexture, true);
    middle.setTextureRect(sf::IntRect({0, 0},
        {static_cast<int>(windowWidth), static_cast<int>(midThickness)}));

    // Backgrounds for the two worlds
    sf::RectangleShape topBackground({windowWidth, platformTop});
    topBackground.setPosition({0.f, 0.f});
    topBackground.setFillColor(sf::Color(135, 190, 235));    // bright sky

    sf::RectangleShape bottomBackground({windowWidth, windowHeight - platformBottom});
    bottomBackground.setPosition({0.f, platformBottom});
    bottomBackground.setFillColor(sf::Color(40, 10, 30));    // nightmare

    // Clouds drifting across the sky (top world only)
    std::vector<Cloud> clouds;

    // addCloud(texture, x, y, speed)
    auto addCloud = [&](const sf::Texture& tex, float x, float y, float cloudSpeed)
    {
        Cloud c{sf::Sprite(tex), cloudSpeed};
        c.sprite.setPosition({x, y});
        c.sprite.setColor(sf::Color(255, 255, 255, 235));
        clouds.push_back(c);
    };

    addCloud(cloudBigTexture,    60.f,  70.f, 12.f);
    addCloud(cloudSmallTexture, 330.f,  45.f, 20.f);
    addCloud(cloudBigTexture,   560.f, 130.f,  9.f);
    addCloud(cloudSmallTexture, 700.f,  95.f, 16.f);
    addCloud(cloudSmallTexture, 180.f, 170.f, 14.f);

    // Move the clouds; when one leaves the right edge, bring it back on the left
    auto updateClouds = [&](float dtSeconds)
    {
        for (auto& c : clouds)
        {
            c.sprite.move({c.speed * dtSeconds, 0.f});

            float w = c.sprite.getGlobalBounds().size.x;
            if (c.sprite.getPosition().x > windowWidth)
                c.sprite.setPosition({-w, c.sprite.getPosition().y});
        }
    };

    // Exit door (top world, right edge), drawn with the door image
    sf::RectangleShape goal({40.f, 60.f});
    goal.setPosition({740.f, platformTop - 60.f});
    goal.setTexture(&doorTexture, true);

    // Player (this shape is invisible: it only holds the position;
    // the sprite is drawn on top of it)
    const sf::Vector2f startPos{60.f, platformTop - playerSize};
    sf::CircleShape player(playerSize / 2.f);
    player.setFillColor(sf::Color::Green);
    player.setPosition(startPos);

    bool inTopWorld = true;

    // Physics
    sf::Vector2f velocity{0.f, 0.f};
    const float speed = 300.f;
    const float gravity = 1500.f;
    const float jumpSpeed = -650.f;  // away from the platform in the top world
    bool onGround = false;

    // Nightmare meter: 0 = empty, 1 = full (full means you lose)
    float nightmare = 0.f;
    float nightmareFillTime = 7.f;           // seconds to fill (set per level)
    const float nightmareDrainTime = 3.5f;   // seconds to empty in the top world
    float elapsed = 0.f;                     // total time, used for blinking

    // The meter bar (top-left corner)
    const float barWidth = 200.f;
    const float barHeight = 14.f;

    sf::RectangleShape barBack({barWidth, barHeight});
    barBack.setPosition({20.f, 15.f});
    barBack.setFillColor(sf::Color(30, 30, 40));
    barBack.setOutlineThickness(2.f);
    barBack.setOutlineColor(sf::Color::White);

    sf::RectangleShape barFill({0.f, barHeight});
    barFill.setPosition({20.f, 15.f});

    // Game state and level progress
    GameState state = GameState::Title;
    const int totalLevels = 19;
    int currentLevel = 0;

    // Keep names at 22 characters or fewer so they fit between the meter
    // bar and the progress squares.
    const std::string levelNames[totalLevels] = {
        "1: Learn to Shift",
        "2: The Nightmare Below",
        "3: Mind the Gap",
        "4: Zigzag",
        "5: Timing Is Key",
        "6: The Long Way Down",
        "7: The Needle",
        "8: Monster Alley",
        "9: Tight Fit",
        "10: The Grinder",
        "11: Deep Breath",
        "12: Mirror Maze",
        "13: Leap of Faith",
        "14: The Gauntlet",
        "15: Pressure",
        "16: Final Shift" ,
        "17: Spike Garden",
        "18: Echo of the End",
        "19: Double Lock"
    };

    // Texts: in-game
    sf::Text levelText(font, "", 14);
    levelText.setFillColor(sf::Color(20, 30, 50));

    sf::Text hintText(font, "A/D MOVE   SPACE JUMP   SHIFT SWAP WORLDS", 12);
    hintText.setFillColor(sf::Color(200, 200, 220));

    // Texts: title screen
    sf::Text titleText(font, "SHIFT", 48);
    titleText.setFillColor(sf::Color(20, 30, 50));

    sf::Text subtitleText(font, "TWO REALITIES", 20);
    subtitleText.setFillColor(sf::Color(20, 30, 50));

    sf::Text startText(font, "PRESS ENTER TO START", 14);
    startText.setFillColor(sf::Color(230, 230, 240));

    sf::Text jamText(font, "GAME OFF 2026", 10);
    jamText.setFillColor(sf::Color(150, 120, 170));

    // Texts: win screen
    sf::Text winText(font, "YOU ESCAPED!", 36);
    winText.setFillColor(sf::Color(255, 210, 50));          // gold letters
    winText.setOutlineThickness(5.f);
    winText.setOutlineColor(sf::Color(60, 40, 0));          // dark edge so they stand out

    sf::Text thanksText(font, "THANKS FOR PLAYING", 14);
    thanksText.setFillColor(sf::Color(20, 30, 50));         // dark blue on the sky

    sf::Text continueText(font, "PRESS ENTER", 14);
    continueText.setFillColor(sf::Color(230, 230, 240));    // light on the dark lower half

    // Helper: center a text horizontally at height y
    auto centerText = [&](sf::Text& t, float y)
    {
        sf::FloatRect b = t.getLocalBounds();
        t.setPosition({(windowWidth - b.size.x) / 2.f - b.position.x, y});
    };
        // Extra hint for level 1 (gold, like the pads)
    sf::Text gateHintText(font, "STEP ON THE GOLD PAD TO OPEN THE GOLD WALL", 12);
    gateHintText.setFillColor(sf::Color(230, 190, 60));

    centerText(hintText, windowHeight - 32.f);
    centerText(gateHintText, windowHeight - 52.f);
    centerText(titleText, 70.f);
    centerText(subtitleText, 150.f);
    centerText(startText, 525.f);
    centerText(jamText, 560.f);
    centerText(winText, 80.f);
    centerText(thanksText, 145.f);
    centerText(continueText, 525.f);

    // ---- How to play (title screen) ----
    // A dark panel behind the text so it is easy to read
    sf::RectangleShape helpPanel({680.f, 158.f});
    helpPanel.setPosition({60.f, 358.f});
    helpPanel.setFillColor(sf::Color(0, 0, 0, 140));      // black, a bit see-through
    helpPanel.setOutlineThickness(2.f);
    helpPanel.setOutlineColor(sf::Color(230, 190, 60));   // gold border

    const sf::Color keyColor(230, 190, 60);      // gold: the keys
    const sf::Color textColor(220, 220, 235);    // light: the explanations

    std::vector<sf::Text> helpTexts;

    // addHelp(text, x, y, color): one line at an exact position
    auto addHelp = [&](const std::string& s, float x, float y, sf::Color color)
    {
        sf::Text t(font, s, 12);
        t.setFillColor(color);
        t.setPosition({x, y});
        helpTexts.push_back(t);
    };

    // addHelpCentered(text, y, color): one line centered on the screen
    auto addHelpCentered = [&](const std::string& s, float y, sf::Color color)
    {
        sf::Text t(font, s, 12);
        t.setFillColor(color);
        centerText(t, y);
        helpTexts.push_back(t);
    };

    addHelpCentered("HOW TO PLAY", 368.f, keyColor);

    // Controls: two columns, each with a gold key and a light explanation
    addHelp("A/D",   100.f, 394.f, keyColor);   addHelp("MOVE",         190.f, 394.f, textColor);
    addHelp("SPACE", 420.f, 394.f, keyColor);   addHelp("JUMP",         510.f, 394.f, textColor);
    addHelp("SHIFT", 100.f, 418.f, keyColor);   addHelp("SWAP WORLDS",  190.f, 418.f, textColor);
    addHelp("ESC",   420.f, 418.f, keyColor);   addHelp("BACK TO TITLE", 510.f, 418.f, textColor);

    // The rules of the game
    addHelpCentered("REACH THE DOOR IN THE SUNNY WORLD",        452.f, textColor);
    addHelpCentered("THE DARK WORLD FILLS YOUR NIGHTMARE BAR",  474.f, textColor);
    addHelpCentered("STEP ON GOLD PADS TO OPEN GOLD WALLS",     496.f, textColor);

    // Helper: do the player's square and a rectangle overlap?
    auto overlaps = [](sf::Vector2f p, float size, const sf::RectangleShape& r)
    {
        sf::Vector2f rp = r.getPosition();
        sf::Vector2f rs = r.getSize();
        return p.x < rp.x + rs.x && p.x + size > rp.x &&
               p.y < rp.y + rs.y && p.y + size > rp.y;
    };

    // Level objects. These are declared here (above restart) so that
    // restart() can close the gates and reset the pads.
    std::vector<Obstacle> obstacles;
    std::vector<Switch> switches;

    // Helper: send the player back to the start (silent)
    auto restart = [&]()
    {
        player.setPosition(startPos);
        velocity = {0.f, 0.f};
        inTopWorld = true;
        onGround = false;
        nightmare = 0.f;
        facing = 1.f;

        // Dying (or loading a level) closes every gate and resets every pad
        for (auto& o : obstacles)
            o.open = false;
        for (auto& s : switches)
            s.pressed = false;
    };

    // Helper: the player dies (red burst + sound + restart)
    auto die = [&]()
    {
        sf::Vector2f p = player.getPosition();
        emitParticles(sf::Vector2f(p.x + playerSize / 2.f, p.y + playerSize / 2.f),
                      sf::Color(255, 80, 80), 25, 220.f);

        deathSound.play();
        restart();
    };

    // Helpers: start and stop the music
    auto startMusic = [&]()
    {
        musicMix = 0.f;
        calmMusic.setVolume(musicVolume);
        nightmareMusic.setVolume(0.f);
        calmMusic.play();
        nightmareMusic.play();
    };

    auto stopMusic = [&]()
    {
        calmMusic.stop();
        nightmareMusic.stop();
    };

    // addObstacle(inTopWorld, deadly, x, width, height)
    // Solid obstacles are drawn with a brick texture; deadly ones as spikes.
    auto addObstacle = [&](bool topWorld, bool deadly, float x, float width, float height)
    {
        Obstacle o{sf::RectangleShape({width, height}), topWorld, deadly};
        float y = topWorld ? platformTop - height : platformBottom;
        o.shape.setPosition({x, y});

        if (deadly)
        {
            o.shape.setFillColor(sf::Color(200, 40, 40));   // not drawn: spikes are
        }
        else
        {
            o.shape.setTexture(topWorld ? &brickLightTexture : &brickDarkTexture, true);
            o.shape.setTextureRect(sf::IntRect({0, 0},
                {static_cast<int>(width), static_cast<int>(height)}));
            o.shape.setOutlineThickness(-2.f);
            o.shape.setOutlineColor(topWorld ? sf::Color(40, 25, 15)
                                             : sf::Color(25, 10, 35));
        }

        obstacles.push_back(o);
    };

    // addGate(inTopWorld, x, width, height, id)
    // A gate is a solid wall, drawn gold, that a switch with the same id can open.
    auto addGate = [&](bool topWorld, float x, float width, float height, int id)
    {
        addObstacle(topWorld, false, x, width, height);   // normal solid wall first
        Obstacle& g = obstacles.back();                   // the one we just added
        g.gateId = id;
        g.shape.setTexture(nullptr);                      // drop the brick texture
        g.shape.setFillColor(sf::Color(230, 190, 60));    // gold
        g.shape.setOutlineColor(sf::Color(120, 80, 10));
    };

    // addSwitch(inTopWorld, x, id)
    // A flat 40 x 8 pad lying on the platform. Stepping on it opens every
    // gate that has the same id.
    auto addSwitch = [&](bool topWorld, float x, int id)
    {
        Switch s{sf::RectangleShape({40.f, 8.f}), topWorld, id, false};
        s.pad.setPosition({x, topWorld ? platformTop - 8.f : platformBottom});
        s.pad.setFillColor(sf::Color(230, 190, 60));
        switches.push_back(s);
    };

    // Monsters (bottom world only, hanging from the middle platform)
    std::vector<Monster> monsters;

    // addMonster(startX, minX, maxX, speed)
    auto addMonster = [&](float startX, float minX, float maxX, float monsterSpeed)
    {
        Monster m{sf::RectangleShape({monsterSize, monsterSize}),
                  minX, maxX, monsterSpeed, 1.f};
        m.body.setPosition({startX, platformBottom});
        m.body.setFillColor(sf::Color(200, 50, 90));
        monsters.push_back(m);
    };

    // Build a level: clear the old one, add the new obstacles and monsters
        // Build a level: clear the old one, add the new obstacles and monsters
    auto loadLevel = [&](int index)
    {
        obstacles.clear();
        monsters.clear();
        switches.clear();

        // Gold gates and pads: addGate(inTopWorld, x, width, height, id)
        //                      addSwitch(inTopWorld, x, id)
        // A pad opens every gate with the same id. A gate in the top world is
        // paired with a solid bottom wall under it, so you cannot dive beneath.

        if (index == 0)
        {
            // Level 1: learn to shift, then learn the gold pad.
            nightmareFillTime = 8.f;
            addObstacle(true, false, 380.f, 40.f, 220.f);
            addGate(true, 600.f, 40.f, 255.f, 0);            // gold wall before the door
            addObstacle(false, false, 580.f, 80.f, 265.f);   // no diving under the gate
            addSwitch(false, 200.f, 0);                      // pad in the bottom world
        }
        else if (index == 1)
        {
            // Level 2: a wide deadly strip, a hanging block and two monsters
            nightmareFillTime = 7.f;
                addObstacle(true, false, 120.f, 60.f, 60.f);
                addObstacle(true, true, 230.f, 300.f, 30.f);
                addObstacle(false, false, 360.f, 60.f, 60.f);
                addMonster(250.f, 240.f, 320.f, 70.f);
                addMonster(460.f, 440.f, 550.f, 80.f);
                addGate(true, 620.f, 40.f, 255.f, 0);
                addObstacle(false, false, 600.f, 80.f, 265.f);
                addSwitch(false, 470.f, 0);
        }
        else if (index == 2)
        {
            // Level 3: go under the first strip, land in the gap, jump the second
            nightmareFillTime = 8.f;
            addObstacle(true,  true,  180.f, 280.f, 30.f);   // top: wide deadly strip
            addObstacle(true,  true,  540.f, 160.f, 30.f);   // top: shorter strip (jumpable)
            addObstacle(false, false, 300.f,  40.f, 70.f);   // bottom: hanging block
            addMonster(200.f, 190.f, 260.f, 80.f);
            addMonster(370.f, 350.f, 420.f, 100.f);
            addGate(true, 706.f, 30.f, 255.f, 0);            // right before the door
            addObstacle(false, false, 690.f, 50.f, 265.f);
            addSwitch(false, 420.f, 0);
        }
        else if (index == 3)
        {
            // Level 4: zigzag. Chain shifts, and this time the pad is in the
            // sun and the gate is in the dark.
            nightmareFillTime = 6.f;
            addObstacle(true,  false, 180.f, 40.f, 200.f);   // top wall: dive before it
            addObstacle(false, false, 330.f, 40.f, 200.f);   // bottom wall: surface before it
            addObstacle(true,  true,  380.f, 50.f,  30.f);   // top spikes: jump them
            addObstacle(true,  false, 500.f, 40.f, 200.f);   // top wall: dive again
            addObstacle(false, false, 650.f, 40.f, 200.f);   // bottom wall: surface again
            addObstacle(true,  true,  680.f, 30.f,  30.f);   // last spikes before the door
            addGate(false, 545.f, 30.f, 265.f, 0);           // gate in the bottom world
            addSwitch(true, 270.f, 0);                       // pad in the top world
        }
        else if (index == 4)
        {
            // Level 5: timing. Monsters guard the spots where you must surface.
            nightmareFillTime = 5.5f;
            addObstacle(true,  false, 160.f, 40.f, 210.f);   // top wall
            addObstacle(false, false, 360.f, 40.f, 200.f);   // bottom wall (stops you skipping the top)
            addObstacle(true,  true,  390.f, 60.f,  30.f);   // top spikes
            addObstacle(true,  false, 510.f, 40.f, 210.f);   // top wall
            addObstacle(true,  true,  660.f, 60.f,  30.f);   // spikes before the door
            addMonster(230.f, 200.f, 260.f,  90.f);          // guards the first surfacing spot
            addMonster(660.f, 640.f, 700.f, 110.f);          // guards the second one
            addGate(true, 635.f, 25.f, 255.f, 0);
            addObstacle(false, false, 620.f, 50.f, 265.f);
            addSwitch(false, 250.f, 0);                      // under monster 1
        }
        else if (index == 5)
        {
            // Level 6: one spike strip too wide to jump, a monster gauntlet
            // underneath it, and a short meter.
            nightmareFillTime = 4.5f;
            addObstacle(true,  true,  160.f, 320.f, 30.f);   // top: unjumpable strip, go under
            addObstacle(false, false, 580.f,  40.f, 200.f);  // bottom wall: surface before it
            addObstacle(true,  true,  660.f,  30.f, 30.f);   // top: last hop before the door
            addMonster(200.f, 200.f, 250.f, 110.f);
            addMonster(380.f, 370.f, 420.f, 100.f);
            addGate(true, 520.f, 30.f, 255.f, 0);
            addObstacle(false, false, 505.f, 60.f, 265.f);
            addSwitch(false, 300.f, 0);                      // between the two monsters
        }
        else if (index == 6)
        {
            // Level 7: The Needle. Dive under a wide wall, surface in a narrow
            // window, cross a bottom wall on top, dive again.
            nightmareFillTime = 1.4f;
            addObstacle(true,  false, 130.f, 120.f, 255.f);  // top wall
            addObstacle(false, false, 290.f,  40.f, 265.f);  // bottom wall
            addObstacle(true,  false, 400.f, 120.f, 255.f);  // top wall
            addObstacle(false, false, 590.f,  40.f, 265.f);  // bottom wall
            addMonster(200.f, 170.f, 230.f, 120.f);
            addMonster(460.f, 450.f, 480.f, 130.f);
            addGate(true, 670.f, 30.f, 255.f, 0);
            addObstacle(false, false, 660.f, 50.f, 265.f);
            addSwitch(false, 340.f, 0);                      // right after the first dive
        }
        else if (index == 7)
        {
            // Level 8: Monster Alley. One long run underneath, time the monsters.
            nightmareFillTime = 2.0f;
            addObstacle(true, false, 160.f, 280.f, 255.f);   // long top wall
            addObstacle(true, true,  500.f,  90.f,  30.f);   // spikes on top
            addMonster(210.f, 200.f, 270.f, 170.f);
            addMonster(390.f, 330.f, 430.f, 190.f);
            addMonster(570.f, 570.f, 670.f, 160.f);
            addGate(true, 650.f, 30.f, 255.f, 0);
            addObstacle(false, false, 635.f, 60.f, 265.f);
            addSwitch(false, 470.f, 0);                      // between monsters 2 and 3
        }
        else if (index == 8)
        {
            // Level 9: Stepping Stones. The way under the last wall is locked
            // from the dark side; the pad is up in the sun.
            nightmareFillTime = 1.5f;
            addObstacle(true,  false, 130.f,  50.f, 255.f);
            addObstacle(false, false, 330.f,  40.f, 265.f);
            addObstacle(true,  false, 560.f,  50.f, 255.f);
            addObstacle(true,  true,  650.f,  50.f,  30.f);  // spikes before the door
            addMonster(170.f, 160.f, 260.f, 150.f);
            addMonster(520.f, 510.f, 570.f, 150.f);
            addGate(false, 575.f, 30.f, 265.f, 0);           // locks the run under the wall
            addSwitch(true, 250.f, 0);
        }
        else if (index == 9)
        {
            // Level 10: The Grinder. Walk LEFT first to hit the pad, then dive.
            nightmareFillTime = 2.2f;
            addObstacle(true,  false, 120.f, 240.f, 255.f);
            addObstacle(true,  true,  370.f,  40.f,  30.f);
            addObstacle(false, false, 420.f,  40.f, 265.f);
            addObstacle(true,  false, 540.f, 140.f, 255.f);
            addMonster(170.f, 160.f, 210.f, 150.f);
            addMonster(290.f, 280.f, 330.f, 170.f);
            addMonster(580.f, 570.f, 620.f, 180.f);
            addGate(false, 550.f, 30.f, 265.f, 0);           // locks the first run
            addSwitch(false, 250.f, 0);                        // behind the start
        }
        else if (index == 10)
        {
            // Level 11: Deep Breath. Long bottom section, locked halfway.
            nightmareFillTime = 6.0f;
            addObstacle(true, false, 100.f, 550.f, 250.f);   // Huge block on top
            addMonster(200.f, 150.f, 600.f, 130.f);
            addMonster(400.f, 150.f, 600.f, 140.f);
            addObstacle(false, true, 300.f, 100.f, 30.f);    // Spikes on bottom ceiling
            addGate(false, 430.f, 30.f, 265.f, 0);           // halfway through the run
            addSwitch(false, 200.f, 0);                       // behind the start
        }
        else if (index == 11)
        {
            // Level 12: Mirror Maze - Rapid shifting
            nightmareFillTime = 4.0f;
            for (int i = 0; i < 6; i++)
                addObstacle(i % 2 == 0, false, 150.f + i * 100.f, 30.f, 180.f);
            addMonster(200.f, 80.f, 350.f, 350.f);
            addMonster(500.f, 340.f, 650.f, 350.f);
            addGate(true, 700.f, 25.f, 255.f, 0);
            addObstacle(false, false, 690.f, 50.f, 265.f);
            addSwitch(false, 385.f, 0);                      // in the maze
        }
        else if (index == 12)
        {
            // Level 13: Leap of Faith - Mid-air shifts
            nightmareFillTime = 5.0f;
            addObstacle(true,  true,  200.f, 150.f,  30.f);
            addObstacle(false, false, 200.f, 150.f, 150.f);
            addObstacle(true,  false, 450.f, 150.f, 200.f);
            addMonster(400.f, 350.f, 600.f, 210.f);
            addMonster(600.f, 500.f, 700.f, 210.f);
            addGate(true, 685.f, 30.f, 255.f, 0);
            addObstacle(false, false, 670.f, 60.f, 265.f);
            addSwitch(false, 150.f, 0);                      // before the bottom block
        }
        else if (index == 13)
        {
            // Level 14: The Gauntlet - Dense obstacles
            nightmareFillTime = 2.5f;
            addMonster(150.f, 80.f, 250.f, 200.f);
            addObstacle(true, true, 130.f, 250.f, 30.f);
            addMonster(350.f, 230.f, 500.f, 170.f);
            addObstacle(true, true, 450.f, 250.f, 30.f);
            addMonster(550.f, 450.f, 600.f, 200.f);
            addGate(true, 400.f, 30.f, 255.f, 0);            // between the two strips
            addObstacle(false, false, 385.f, 60.f, 265.f);
            addSwitch(false, 200.f, 0);                      // under monster 1
        }
        else if (index == 14)
        {
            // Level 15: Pressure - Extremely fast nightmare
            nightmareFillTime = 0.8f;
            addObstacle(true, false, 200.f, 70.f, 200.f);
            addObstacle(true, false, 400.f, 70.f, 200.f);
            addObstacle(true, false, 600.f, 70.f, 200.f);
            addMonster(300.f, 200.f, 520.f, 200.f);
            addMonster(650.f, 600.f, 720.f, 200.f);
            addGate(false, 620.f, 20.f, 265.f, 0);           // locks the first run
            addSwitch(false, 300.f, 0);                        // behind the start
        }
        else if (index == 15)
        {
            // Level 16: Final Shift - The ultimate test
            nightmareFillTime = 1.4f;
            addObstacle(true,  true,  100.f, 200.f,  30.f);
            addMonster(150.f, 100.f, 250.f, 180.f);
            addObstacle(false, false, 350.f,  40.f, 150.f);
            addObstacle(true,  false, 450.f,  40.f, 150.f);
            addObstacle(false, false, 550.f,  40.f, 150.f);
            addObstacle(true,  true,  600.f, 140.f,  30.f);
            addMonster(650.f, 600.f, 720.f, 200.f);
            addGate(true, 310.f, 25.f, 255.f, 0);
            addObstacle(false, false, 300.f, 45.f, 265.f);
            addSwitch(false, 130.f, 0);                      // under the first spike strip
        }
        else if (index == 16)
        {
            // Level 17
            nightmareFillTime = 1.4f;
            addObstacle(true,  false, 135.f, 120.f,  80.f);
            addObstacle(true,  false, 300.f, 120.f, 160.f);
            addObstacle(true,  true,  255.f,  45.f,  20.f);
            addObstacle(true,  true,  455.f, 280.f,  20.f);
            addObstacle(false, true,  130.f, 280.f,  20.f);
            addMonster(425.f, 425.f, 550.f, 200.f);
            addMonster(600.f, 575.f, 650.f, 200.f);
        }
        else if (index == 17)
        {
            // Level 18 
            nightmareFillTime = 1.4f;
            addObstacle(true,  true,  100.f, 200.f,  30.f);
            addMonster(150.f, 100.f, 250.f, 180.f);
            addObstacle(false, false, 350.f,  40.f, 150.f);
            addObstacle(true,  false, 450.f,  40.f, 150.f);
            addObstacle(false, false, 550.f,  40.f, 150.f);
            addObstacle(true,  true,  600.f, 140.f,  30.f);
            addMonster(650.f, 600.f, 720.f, 200.f);
        }
        else if (index == 18)
        {
            // Level 19 
           nightmareFillTime = 1.7f;
            addObstacle(true,  true,  100.f, 50.f, 30.f);
            addObstacle(true,  false,  150.f, 40.f,80.f);
            addMonster(150.f, 100.f, 400.f, 500.f);
            addObstacle(true,  true,  190.f, 50.f, 30.f);
            addObstacle(true,  false,  240.f,40.f,160.f);
            addObstacle(true,  true,  280.f, 50.f, 30.f);
            addSwitch(false, 330.f, 0);
            addObstacle(true,  true,  460.f, 250.f, 30.f);
            addGate(true, 410.f, 25.f, 255.f, 0);
            addGate(false, 410.f, 25.f, 255.f, 0);
            addMonster(400.f, 400.f, 720.f, 400.f);
            addMonster(400.f, 100.f, 720.f, 300.f);
        }

        restart();
    };

    loadLevel(0);

    // One triangle, reused to draw every spike
    sf::ConvexShape spike(3);
    spike.setFillColor(sf::Color(215, 50, 50));
    spike.setOutlineThickness(1.5f);
    spike.setOutlineColor(sf::Color(120, 15, 25));

        // Ending scene
    sf::RectangleShape winDoor = goal;     // a copy of the exit door
    winDoor.setPosition({windowWidth / 2.f + 30.f, platformTop - 60.f});
    float confettiTimer = 0.f;             // spawns confetti at a steady rate
    sf::Clock clock;

    while (window.isOpen())
    {
        // Never let one slow frame become a huge time step
        float dt = std::min(clock.restart().asSeconds(), 1.f / 30.f);
        elapsed += dt;

        // +1 in the top world (gravity down), -1 in the bottom world (gravity up)
        float dir = inTopWorld ? 1.f : -1.f;

        // Events
        while (const auto event = window.pollEvent())
        {
            if (event->is<sf::Event::Closed>())
            {
                window.close();
            }

            if (const auto* keyPressed = event->getIf<sf::Event::KeyPressed>())
            {
                // Title screen: Enter starts a new game
                if (state == GameState::Title &&
                    keyPressed->code == sf::Keyboard::Key::Enter)
                {
                    state = GameState::Playing;
                    currentLevel = 0;
                    particles.clear();
                    loadLevel(0);
                    startMusic();
                }
                // Win screen: Enter returns to the title
                else if (state == GameState::Won &&
                         keyPressed->code == sf::Keyboard::Key::Enter)
                {
                    state = GameState::Title;
                }
                else if (state == GameState::Playing)
                {
                    // Escape: back to the title screen
                    if (keyPressed->code == sf::Keyboard::Key::Escape)
                    {
                        state = GameState::Title;
                        stopMusic();
                    }

                    // Shift: swap worlds
                    if (keyPressed->code == sf::Keyboard::Key::LShift ||
                        keyPressed->code == sf::Keyboard::Key::RShift)
                    {
                        // Where would the player appear after the shift?
                        sf::Vector2f p = player.getPosition();
                        sf::Vector2f mirrored{p.x, windowHeight - p.y - playerSize};
                        bool targetTop = !inTopWorld;

                        // Blocked if a solid obstacle already occupies that spot
                        // (an open gate does not count)
                        bool blocked = false;
                        for (const auto& o : obstacles)
                        {
                            if (o.inTopWorld == targetTop && !o.deadly && !o.open &&
                                overlaps(mirrored, playerSize, o.shape))
                            {
                                blocked = true;
                            }
                        }

                        if (!blocked)
                        {
                            inTopWorld = targetTop;
                            player.setPosition(mirrored);
                            velocity.y = -velocity.y;
                            dir = inTopWorld ? 1.f : -1.f;
                            shiftSound.play();

                            // Effects
                            emitParticles(sf::Vector2f(player.getPosition().x + playerSize / 2.f,
                                                       player.getPosition().y + playerSize / 2.f),
                                          inTopWorld ? sf::Color::White : sf::Color(150, 50, 200),
                                          15, 150.f);
                        }
                    }
                }
            }
        }
          for (auto it = particles.begin(); it != particles.end(); )
        {
            it->lifetime -= dt;
            if (it->lifetime <= 0.f)
            {
                it = particles.erase(it);
            }
            else
            {
                it->shape.move(it->velocity * dt);

                sf::Color c = it->shape.getFillColor();
                c.a = static_cast<std::uint8_t>(255.f * (it->lifetime / it->maxLife));
                it->shape.setFillColor(c);
                ++it;
            }
        }
        // ---------- Title screen ----------
        if (state == GameState::Title)
        {
            // Reset the bottom color (the meter tint only applies while playing)
            bottomBackground.setFillColor(sf::Color(40, 10, 30));

            updateClouds(dt);

            window.clear(sf::Color::Black);
            window.draw(topBackground);

            for (const auto& c : clouds)
                window.draw(c.sprite);

            window.draw(bottomBackground);
            window.draw(middle);

            // The player, standing on top and mirrored underneath
            playerSprite.setScale({1.f, 1.f});
            playerSprite.setPosition({windowWidth / 2.f, platformTop - playerSize / 2.f});
            window.draw(playerSprite);

            playerSprite.setScale({1.f, -1.f});
            playerSprite.setPosition({windowWidth / 2.f, platformBottom + playerSize / 2.f});
            window.draw(playerSprite);

            window.draw(titleText);
            window.draw(subtitleText);
             window.draw(helpPanel);
            for (const auto& t : helpTexts)
                window.draw(t);

            if (static_cast<int>(elapsed * 2.f) % 2 == 0)   // blink
                window.draw(startText);

            window.draw(jamText);
            window.display();
            continue;
        }

        // ---------- Win screen ----------
        if (state == GameState::Won)
        {
            updateClouds(dt);

            // Confetti: a new piece every 0.03 seconds, falling from the top
            static const sf::Color palette[] = {
                sf::Color(255, 210, 50), sf::Color::White,
                sf::Color(150, 50, 200), sf::Color(255, 120, 160),
                sf::Color(90, 200, 255)
            };

            confettiTimer += dt;
            while (confettiTimer > 0.03f)
            {
                confettiTimer -= 0.03f;

                Particle p;
                p.shape.setSize({randomFloat(5.f, 9.f), randomFloat(5.f, 9.f)});
                p.shape.setPosition({randomFloat(0.f, windowWidth), -10.f});
                p.shape.setFillColor(palette[static_cast<int>(randomFloat(0.f, 4.99f))]);
                p.velocity = {randomFloat(-40.f, 40.f), randomFloat(90.f, 200.f)};
                p.maxLife = randomFloat(3.f, 4.5f);
                p.lifetime = p.maxLife;
                particles.push_back(p);
            }

            window.clear(sf::Color::Black);
            window.draw(topBackground);

            for (const auto& c : clouds)
                window.draw(c.sprite);

            window.draw(bottomBackground);
            window.draw(middle);
            window.draw(winDoor);

            // The player hops in front of the door
            float hop = std::abs(std::sin(elapsed * 5.f)) * 14.f;
            playerSprite.setScale({1.f, 1.f});
            playerSprite.setPosition({windowWidth / 2.f - 30.f,
                                      platformTop - playerSize / 2.f - hop});
            window.draw(playerSprite);

            for (const auto& p : particles)
                window.draw(p.shape);

            window.draw(winText);
            window.draw(thanksText);

            if (static_cast<int>(elapsed * 2.f) % 2 == 0)   // blink
                window.draw(continueText);

            window.display();
            continue;
        }
        // ---------- Playing ----------

        updateClouds(dt);
    

        // Music crossfade: slide musicMix toward 0 (top world) or 1 (bottom world)
        float mixTarget = inTopWorld ? 0.f : 1.f;
        float mixStep = 3.f * dt;   // full fade in about a third of a second

        if (musicMix < mixTarget)
            musicMix = std::min(mixTarget, musicMix + mixStep);
        else if (musicMix > mixTarget)
            musicMix = std::max(mixTarget, musicMix - mixStep);

        calmMusic.setVolume(musicVolume * (1.f - musicMix));
        nightmareMusic.setVolume(musicVolume * musicMix);

        // Horizontal input
        float moveX = 0.f;

        if (sf::Keyboard::isKeyPressed(sf::Keyboard::Key::A) ||
            sf::Keyboard::isKeyPressed(sf::Keyboard::Key::Left))
            moveX -= 1.f;

        if (sf::Keyboard::isKeyPressed(sf::Keyboard::Key::D) ||
            sf::Keyboard::isKeyPressed(sf::Keyboard::Key::Right))
            moveX += 1.f;

        // Remember which way the player is facing (for the sprite)
        if (moveX > 0.f)
            facing = 1.f;
        else if (moveX < 0.f)
            facing = -1.f;

        // Jump input (jump direction flips with gravity)
        bool jumpPressed =
            sf::Keyboard::isKeyPressed(sf::Keyboard::Key::Space) ||
            sf::Keyboard::isKeyPressed(sf::Keyboard::Key::W) ||
            sf::Keyboard::isKeyPressed(sf::Keyboard::Key::Up);

        if (jumpPressed && onGround)
        {
            velocity.y = jumpSpeed * dir;
            onGround = false;
            jumpSound.play();

            // Dust particles at the feet
            sf::Vector2f ppos = player.getPosition();
            float feetY = inTopWorld ? ppos.y + playerSize : ppos.y;
            emitParticles(sf::Vector2f(ppos.x + playerSize / 2.f, feetY),
                          sf::Color(200, 200, 200, 150), 8, 80.f);
        }

        velocity.x = moveX * speed;
        velocity.y += gravity * dir * dt;

        sf::Vector2f pos = player.getPosition();

        // ---- 1) Move horizontally, then push out of solid obstacles ----
        pos.x += velocity.x * dt;

        if (pos.x < 0.f)
            pos.x = 0.f;
        if (pos.x > windowWidth - playerSize)
            pos.x = windowWidth - playerSize;

        for (const auto& o : obstacles)
        {
            if (o.inTopWorld != inTopWorld || o.deadly || o.open)
                continue;
            if (!overlaps(pos, playerSize, o.shape))
                continue;

            sf::Vector2f op = o.shape.getPosition();
            sf::Vector2f os = o.shape.getSize();

            if (velocity.x > 0.f)
                pos.x = op.x - playerSize;   // hit its left side
            else if (velocity.x < 0.f)
                pos.x = op.x + os.x;         // hit its right side
        }

        // ---- 2) Move vertically, then push out of solid obstacles ----
        pos.y += velocity.y * dt;

        if (pos.y < 0.f)
        {
            pos.y = 0.f;
            velocity.y = 0.f;
        }
        if (pos.y > windowHeight - playerSize)
        {
            pos.y = windowHeight - playerSize;
            velocity.y = 0.f;
        }

        onGround = false;

        for (const auto& o : obstacles)
        {
            if (o.inTopWorld != inTopWorld || o.deadly || o.open)
                continue;
            if (!overlaps(pos, playerSize, o.shape))
                continue;

            sf::Vector2f op = o.shape.getPosition();
            sf::Vector2f os = o.shape.getSize();

            bool movingTowardGround = (velocity.y * dir > 0.f);

            if (movingTowardGround)
            {
                // Land on the obstacle's surface
                pos.y = inTopWorld ? op.y - playerSize : op.y + os.y;
                onGround = true;
            }
            else
            {
                // Bump into the obstacle's other side
                pos.y = inTopWorld ? op.y + os.y : op.y - playerSize;
            }
            velocity.y = 0.f;
        }

        // Middle platform collision
        if (inTopWorld)
        {
            if (pos.y + playerSize > platformTop)
            {
                pos.y = platformTop - playerSize;
                velocity.y = 0.f;
                onGround = true;
            }
        }
        else
        {
            if (pos.y < platformBottom)
            {
                pos.y = platformBottom;
                velocity.y = 0.f;
                onGround = true;
            }
        }

        player.setPosition(pos);

        // ---- 2b) Switches: stepping on a pad opens its gates ----
        for (auto& s : switches)
        {
            if (s.pressed || s.inTopWorld != inTopWorld)
                continue;                              // already pressed, or other world
            if (!overlaps(pos, playerSize, s.pad))
                continue;                              // not standing on it

            s.pressed = true;
            shiftSound.play();
            emitParticles({s.pad.getPosition().x + 20.f, s.pad.getPosition().y},
                          sf::Color(230, 190, 60), 14, 140.f);

            for (auto& o : obstacles)
                if (o.gateId == s.id)                  // same id = same pair
                    o.open = true;                     // the gate is now ignored
        }

        // ---- 3) Deadly obstacles (slightly forgiving hitbox) ----
        for (const auto& o : obstacles)
        {
            if (o.inTopWorld != inTopWorld || !o.deadly)
                continue;

            if (overlaps({pos.x + 4.f, pos.y + 4.f}, playerSize - 8.f, o.shape))
            {
                die();
                break;
            }
        }

        // ---- 4) Monsters: patrol back and forth ----
        for (auto& m : monsters)
        {
            sf::Vector2f mp = m.body.getPosition();
            mp.x += m.direction * m.speed * dt;

            if (mp.x > m.maxX)
            {
                mp.x = m.maxX;
                m.direction = -1.f;
            }
            if (mp.x < m.minX)
            {
                mp.x = m.minX;
                m.direction = 1.f;
            }

            m.body.setPosition(mp);
        }

        // Monsters only hurt you in the bottom world
        if (!inTopWorld)
        {
            sf::Vector2f p = player.getPosition();

            for (const auto& m : monsters)
            {
                if (overlaps({p.x + 4.f, p.y + 4.f}, playerSize - 8.f, m.body))
                {
                    die();
                    break;
                }
            }
        }

        // ---- 5) Nightmare meter ----
        if (!inTopWorld)
            nightmare += dt / nightmareFillTime;
        else
            nightmare -= dt / nightmareDrainTime;

        if (nightmare < 0.f)
            nightmare = 0.f;

        if (nightmare >= 1.f)
            die();   // the nightmare consumed you

        // ---- 6) Reaching the exit door (top world only) ----
        if (inTopWorld && overlaps(player.getPosition(), playerSize, goal))
        {
            winSound.play();
            currentLevel++;

         if (currentLevel >= totalLevels)
            {
                state = GameState::Won;
                stopMusic();
                particles.clear();       // remove leftover sparks
                confettiTimer = 0.f;
            }
            else
            {
                loadLevel(currentLevel);
            }
        }

        // Update the bar: width follows the meter, color goes purple -> red
        barFill.setSize({barWidth * nightmare, barHeight});
        barFill.setFillColor(sf::Color(
            static_cast<std::uint8_t>(150.f + 80.f * nightmare),
            static_cast<std::uint8_t>(80.f - 50.f * nightmare),
            static_cast<std::uint8_t>(220.f - 180.f * nightmare)
        ));

        // Warning: blink the outline red when the meter is nearly full
        bool blinkRed = nightmare > 0.75f &&
                        static_cast<int>(elapsed * 6.f) % 2 == 0;
        barBack.setOutlineColor(blinkRed ? sf::Color(255, 60, 60) : sf::Color::White);

        // Dynamic nightmare background (reddens as the meter fills)
        sf::Color bottomColor(
            static_cast<std::uint8_t>(40.f + 60.f * nightmare),
            static_cast<std::uint8_t>(10.f * (1.f - nightmare)),
            static_cast<std::uint8_t>(30.f * (1.f - nightmare))
        );
        bottomBackground.setFillColor(bottomColor);

        // Draw
        window.clear(sf::Color::Black);
        window.draw(topBackground);

        // Clouds go right after the sky so everything else is in front of them
        for (const auto& c : clouds)
            window.draw(c.sprite);

        window.draw(bottomBackground);
        window.draw(middle);
        window.draw(goal);

        // Obstacles: solid ones are brick rectangles, deadly ones are rows of spikes
        for (const auto& o : obstacles)
        {
            if (o.open)
                continue;   // an open gate is invisible

            if (!o.deadly)
            {
                window.draw(o.shape);
                continue;
            }

            sf::Vector2f op = o.shape.getPosition();
            sf::Vector2f os = o.shape.getSize();

            int count = std::max(1, static_cast<int>(std::round(os.x / 20.f)));
            float w = os.x / static_cast<float>(count);

            // The base touches the platform; the tips point away from it
            float baseY = o.inTopWorld ? op.y + os.y : op.y;
            float tipY  = o.inTopWorld ? op.y : op.y + os.y;

            for (int i = 0; i < count; ++i)
            {
                spike.setPoint(0, {op.x + static_cast<float>(i) * w, baseY});
                spike.setPoint(1, {op.x + (static_cast<float>(i) + 0.5f) * w, tipY});
                spike.setPoint(2, {op.x + static_cast<float>(i + 1) * w, baseY});
                window.draw(spike);
            }
        }

        // Switch pads (dark once pressed)
        for (auto& s : switches)
        {
            s.pad.setFillColor(s.pressed ? sf::Color(90, 70, 20)
                                         : sf::Color(230, 190, 60));
            window.draw(s.pad);
        }

        // Monsters: upside down (they hang from the platform), gently "breathing"
        for (const auto& m : monsters)
        {
            sf::Vector2f mp = m.body.getPosition();
            float breathe = 1.f + 0.05f * std::sin(elapsed * 6.f + mp.x * 0.05f);

            monsterSprite.setPosition({mp.x + monsterSize / 2.f, mp.y + monsterSize / 2.f});
            monsterSprite.setScale({1.f, -breathe});
            window.draw(monsterSprite);
        }

        // Particles
        for (const auto& p : particles)
            window.draw(p.shape);

        // Player: faces the way it walks, upside down in the bottom world
        sf::Vector2f pp = player.getPosition();
        playerSprite.setPosition({pp.x + playerSize / 2.f, pp.y + playerSize / 2.f});
        playerSprite.setScale({facing, inTopWorld ? 1.f : -1.f});
        window.draw(playerSprite);

        window.draw(barBack);
        window.draw(barFill);

        // Level name, centered at the top (only while a real level is active)
        if (currentLevel < totalLevels)
        {
            levelText.setString(levelNames[currentLevel]);
            centerText(levelText, 16.f);
            window.draw(levelText);
        }

        // Hints, only on the first level
        if (currentLevel == 0)
        {
            window.draw(hintText);
            window.draw(gateHintText);
        }

        window.display();
    }

    return 0;
}