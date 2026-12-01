#ifndef ENTITY_H
#define ENTITY_H

#define ENTITY_HP_MULT        1.5f
#define ENTITY_MONSTER_MULT   1.5f
#define ENTITY_DENSITY        0.15f
#define MIMIC_CHANCE          30
#define MIMIC_LEVEL_BONUS     1
#define CHEST_HEAL_HP         20
#define CHEST_GOLD_BASE       30

typedef enum {
    ENT_TREE = 0,
    ENT_ROCK,
    ENT_HEAL,
    ENT_MONSTER,
    ENT_CHEST
} EntityType;

typedef struct {
    EntityType type;
    int  x, y;
    int  hp, max_hp;

    int  attack;
    int  defense;

    int  drop_item_id;

    int  reward_gold;

    int  heal_hp;
    int  heal_stam;

    int  is_mimic;

    int  alive;
} Entity;

struct Map;
struct Player;

Entity* entity_at(struct Map* m, int x, int y);
int     entity_generate_for_map(struct Map* m, struct Player* p, int level);
void    entity_free(Entity* arr);

int     entity_interact(struct Map* m, struct Player* p, Entity* e,
    char* event_out, int event_sz);

#endif