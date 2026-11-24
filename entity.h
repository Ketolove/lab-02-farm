#ifndef ENTITY_H
#define ENTITY_H

#define ENTITY_HP_MULT      1.5f
#define ENTITY_MONSTER_MULT 1.5f
#define ENTITY_DENSITY      0.15f

typedef enum {
    ENT_TREE = 0,
    ENT_ROCK,
    ENT_HEAL,
    ENT_MONSTER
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
    int  alive;
} Entity;


#endif