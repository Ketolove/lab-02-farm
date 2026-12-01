#define _CRT_SECURE_NO_WARNINGS
#include "entity.h"
#include "map.h"
#include "player.h"
#include "utils.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

Entity* entity_at(Map* m, int x, int y) {
    if (!m || !m->entities) return NULL;
    for (int i = 0; i < m->entity_count; i++) {
        Entity* e = &m->entities[i];
        if (e->alive && e->x == x && e->y == y) return e;
    }
    return NULL;
}

void entity_free(Entity* arr) {
    if (arr) free(arr);
}

static int scaled(int base, float mult, int level) {
    float v = base * (1.0f + mult * (float)(level - 1));
    return (int)(v + 0.5f);
}

static Entity make_chest(int x, int y, int level) {
    Entity e;
    memset(&e, 0, sizeof e);
    e.type = ENT_CHEST;
    e.x = x;
    e.y = y;
    e.alive = 1;
    e.max_hp = 1;
    e.hp = 1;
    e.reward_gold = CHEST_GOLD_BASE * level;

    int trophies[] = {0, 3, 4, 5, 6, 7}; // пусто, семена, лейка, ведро, удобрение, корзина
    e.drop_item_id = trophies[rand() % 3];

    if ((rand() % 100) < MIMIC_CHANCE) {
        e.is_mimic = 1;
        int mimic_level = level + MIMIC_LEVEL_BONUS;
        e.max_hp = scaled(15, ENTITY_MONSTER_MULT, mimic_level);
        e.hp = e.max_hp;
        e.attack = scaled(4, ENTITY_MONSTER_MULT, mimic_level);
        e.defense = scaled(1, ENTITY_MONSTER_MULT, mimic_level);
        e.reward_gold = 20 * mimic_level;
        e.drop_item_id = (rand() % INV_LEN);
    }
    return e;
}

int entity_generate_for_map(Map* m, Player* p, int level) {
    if (!m || !m->grid || !p) return 0;

    int area = m->width * m->height;
    int count = (int)(area * ENTITY_DENSITY);
    if (count < 1) count = 1;

    int max_free = (m->width - 2) * (m->height - 2) - 1;
    if (count > max_free) count = max_free;

    Entity* arr = (Entity*)malloc((size_t)count * sizeof(Entity));
    if (!arr) return 0;
    memset(arr, 0, (size_t)count * sizeof(Entity));

    int placed = 0;
    for (int i = 0; i < count; i++) {
        int x = 1 + rand() % (m->width - 2);
        int y = 1 + rand() % (m->height - 2);
        if (m->grid[y][x] != '.') continue;

        Entity e;
        memset(&e, 0, sizeof e);
        e.x = x;
        e.y = y;
        e.alive = 1;

        int roll = rand() % 100;
        if (roll < 45) {
            e.type = ENT_TREE;
            e.max_hp = scaled(10, ENTITY_HP_MULT, level);
            e.drop_item_id = 1;
            m->grid[y][x] = 'T';
        }
        else if (roll < 60) {
            e.type = ENT_ROCK;
            e.max_hp = scaled(12, ENTITY_HP_MULT, level);
            e.drop_item_id = 2;
            m->grid[y][x] = 'R';
        }
        else if (roll < 78) {
            e.type = ENT_HEAL;
            e.max_hp = 1;
            e.heal_hp = scaled(10, ENTITY_HP_MULT, level);
            e.heal_stam = scaled(5, ENTITY_HP_MULT, level);
            m->grid[y][x] = '+';
        }
        else if (roll < 90) {
            e.type = ENT_MONSTER;
            e.max_hp = scaled(15, ENTITY_MONSTER_MULT, level);
            e.attack = scaled(4, ENTITY_MONSTER_MULT, level);
            e.defense = scaled(1, ENTITY_MONSTER_MULT, level);
            e.reward_gold = 10 * level;
            e.drop_item_id = (rand() % 2) ? 4 : 5; // лейка или ведро?
            m->grid[y][x] = 'M';
        }
        else {
            e = make_chest(x, y, level);
            m->grid[y][x] = 'C';
        }
        e.hp = e.max_hp;
        arr[placed++] = e;
    }

    if (placed == 0) {
        free(arr);
        m->entities = NULL;
        m->entity_count = 0;
        return 1;
    }

    m->entities = arr;
    m->entity_count = placed;
    return 1;
}

static int calc_damage(int atk, int def) {
    int dmg = atk - def / 2;
    return dmg < 1 ? 1 : dmg;
}

int entity_interact(Map* m, Player* p, Entity* e,
    char* event_out, int event_sz) {
    if (!m || !p || !e || !e->alive) return 0;

    switch (e->type) {

    case ENT_TREE:
    case ENT_ROCK: {
        int dmg = calc_damage(p->attack, 0);
        e->hp -= dmg;
        if (e->hp <= 0) {
            e->alive = 0;
            m->grid[e->y][e->x] = '.';
            if (player_add_item(p, e->drop_item_id)) {
                p->run_resources++;
                const char* nm = p->item_catalog[e->drop_item_id] + 2;
                if (event_out)
                    snprintf(event_out, event_sz,
                        "Вы добыли %s (урон %d, предмет в рюкзак).", nm, dmg);
            }
            else {
                if (event_out)
                    snprintf(event_out, event_sz,
                        "Рюкзак полон! Ресурс пропал (урон %d).", dmg);
            }
        }
        else {
            if (event_out)
                snprintf(event_out, event_sz,
                    "Вы ударили %s (урон %d, осталось %d hp).",
                    e->type == ENT_TREE ? "дерево" : "камень",
                    dmg, e->hp);
        }
        return 1;
    }

    case ENT_HEAL: {
        int hp_before = p->cur_hp, st_before = p->cur_stam;
        p->cur_hp += e->heal_hp;
        if (p->cur_hp > p->max_hp) p->cur_hp = p->max_hp;
        p->cur_stam += e->heal_stam;
        if (p->cur_stam > p->max_stam) p->cur_stam = p->max_stam;
        int dh = p->cur_hp - hp_before;
        int ds = p->cur_stam - st_before;

        e->alive = 0;
        m->grid[e->y][e->x] = '.';
        if (event_out)
            snprintf(event_out, event_sz,
                "Вы съели ягоды: +%d HP, +%d стамины.", dh, ds);
        return 1;
    }

    case ENT_CHEST: {
        if (!e->is_mimic) {
            int hp_before = p->cur_hp;
            p->cur_hp += CHEST_HEAL_HP;
            if (p->cur_hp > p->max_hp) p->cur_hp = p->max_hp;
            int healed = p->cur_hp - hp_before;

            p->gold += e->reward_gold;
            int got = player_add_item(p, e->drop_item_id);

            e->alive = 0;
            m->grid[e->y][e->x] = '.';

            if (event_out) {
                if (got)
                    snprintf(event_out, event_sz,
                        "Клад! +%d золота, +%d HP, предмет: %s.",
                        e->reward_gold, healed,
                        p->item_catalog[e->drop_item_id] + 2);
                else
                    snprintf(event_out, event_sz,
                        "Клад! +%d золота, +%d HP. Рюкзак полон — предмет потерян.",
                        e->reward_gold, healed);
            }
            return 1;
        }

        e->type = ENT_MONSTER;
        e->is_mimic = 0;
        m->grid[e->y][e->x] = '$';

        if (event_out)
            snprintf(event_out, event_sz,
                "Мимик! Сундук оказался монстром (hp %d, atk %d, def %d)!",
                e->hp, e->attack, e->defense);

        int dmg_to_monster = calc_damage(p->attack, e->defense);
        e->hp -= dmg_to_monster;

        int dmg_to_hero = calc_damage(e->attack, p->defense);
        p->cur_hp -= dmg_to_hero;
        if (p->cur_hp < 0) p->cur_hp = 0;

        if (e->hp <= 0) {
            e->alive = 0;
            m->grid[e->y][e->x] = '.';
            p->run_monsters++;
            p->gold += e->reward_gold;

            int got_trophy = player_add_item(p, e->drop_item_id);
            if (event_out) {
                if (got_trophy)
                    snprintf(event_out, event_sz,
                        "Мимик повержен! +%d золота, трофей: %s.",
                        e->reward_gold,
                        p->item_catalog[e->drop_item_id] + 2);
                else
                    snprintf(event_out, event_sz,
                        "Мимик повержен! +%d золота. Рюкзак полон — трофей потерян.",
                        e->reward_gold);
            }
            return 1;
        }

        if (p->cur_hp <= 0) {
            if (event_out)
                snprintf(event_out, event_sz,
                    "Мимик нанёс смертельный удар (%d урона).", dmg_to_hero);
            return -1;
        }

        if (event_out)
            snprintf(event_out, event_sz,
                "Бой с мимиком: вы нанесли %d, получили %d. Мимик: %d hp, вы: %d hp.",
                dmg_to_monster, dmg_to_hero, e->hp, p->cur_hp);
        return 1;
    }

    case ENT_MONSTER: {
        int dmg_to_monster = calc_damage(p->attack, e->defense);
        e->hp -= dmg_to_monster;

        int dmg_to_hero = calc_damage(e->attack, p->defense);
        p->cur_hp -= dmg_to_hero;
        if (p->cur_hp < 0) p->cur_hp = 0;

        if (e->hp <= 0) {
            e->alive = 0;
            m->grid[e->y][e->x] = '.';
            p->run_monsters++;
            p->gold += e->reward_gold;

            int got_trophy = player_add_item(p, e->drop_item_id);
            if (event_out) {
                if (got_trophy)
                    snprintf(event_out, event_sz,
                        "Монстр повержен! +%d золота, трофей: %s.",
                        e->reward_gold,
                        p->item_catalog[e->drop_item_id] + 2);
                else
                    snprintf(event_out, event_sz,
                        "Монстр повержен! +%d золота. Рюкзак полон — трофей потерян.",
                        e->reward_gold);
            }
            return 1;
        }

        if (p->cur_hp <= 0) {
            if (event_out)
                snprintf(event_out, event_sz,
                    "Монстр нанёс смертельный удар (%d урона).", dmg_to_hero);
            return -1;
        }

        if (event_out)
            snprintf(event_out, event_sz,
                "Бой: вы нанесли %d, получили %d. Монстр: %d hp, вы: %d hp.",
                dmg_to_monster, dmg_to_hero, e->hp, p->cur_hp);
        return 1;
    }
    }
    return 0;
}