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

int entity_generate_for_map(Map* m, Player* p, int level) {
    if (!m || !m->grid) return 0;

    int area = m->width * m->height;
    int count = (int)(area * ENTITY_DENSITY);
    if (count < 1) count = 1;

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
        if (roll < 50) {
            e.type = ENT_TREE;
            e.max_hp = scaled(10, ENTITY_HP_MULT, level);
            e.drop_item_id = 1;
            m->grid[y][x] = 'T';
        }
        else if (roll < 65) {
            e.type = ENT_ROCK;
            e.max_hp = scaled(12, ENTITY_HP_MULT, level);
            e.drop_item_id = 2;
            m->grid[y][x] = 'R';
        }

        else if (roll < 85) {
            e.type = ENT_HEAL;
            e.max_hp = 1;
            e.heal_hp = scaled(10, ENTITY_HP_MULT, level);
            e.heal_stam = scaled(5, ENTITY_HP_MULT, level);
            m->grid[y][x] = '+';
        }
        else if (roll < 95) {
            e.type = ENT_MONSTER;
            e.max_hp = scaled(15, ENTITY_MONSTER_MULT, level);
            e.attack = scaled(4, ENTITY_MONSTER_MULT, level);
            e.defense = scaled(1, ENTITY_MONSTER_MULT, level);
            e.reward_gold = 10 * level;
            e.drop_item_id = (rand() % 2) ? 3 : 5;
            m->grid[y][x] = 'M';
        }
        else {
            e.type = ENT_CHEST;
            e.max_hp = 0;
            e.drop_item_id = rand() % 2;
            e.reward_gold = 30 * level;
            e.heal_hp = p->max_stam;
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
        e->alive = 0;
        m->grid[e->y][e->x] = '.';
        p->gold += e->reward_gold;
        int got = player_add_item(p, e->drop_item_id);
        if (event_out)
            snprintf(event_out, event_sz,
                got ? "Сундук открыт! +%d золота, предмет: %s."
                : "Сундук открыт! +%d золота. Рюкзак полон.",
                e->reward_gold,
                got ? p->item_catalog[e->drop_item_id] + 2 : "");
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