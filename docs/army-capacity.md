# Camp capacity, and why it grows

The army camp used to have one fixed capacity of 50, marked ESTIMATE in the source. A played village
carries 77 troops that take 98 housing (infantry and archers 1, cavalry/templar/ram 2, catapult 3),
so the camp opened over capacity, every TRAIN button was dead and the only feedback was a brief
"Camp full". Training is one of the two ways to get men back after a battle, so that was a hole in a
core loop, not a cosmetic number.

21f makes the capacity grow with the village, from what the save already models:

    capacity = 110                                   floor: clears the 98 a played village needs
             + 20 x (Keep level - 1)                 the Keep is the Age
             + 10 x (Barracks level - 1)
             + 10 x (Archery Range level - 1)
             + 10 x (Stable level - 1)

Levels come from SaveData::buildings through the base-layout helpers in BuildingData.h
(SaveIndexOfChar / LevelOfChar / AgeOfSave), so nothing new is stored and an old save works as is.

The bar now says where the number comes from ("Keep 1, Barracks 5, Archery 7, Stable 7") and, when he
is over, by how much ("OVER by N"). The blocked-training toast says what to do: "Camp full - upgrade
the Keep or a Barracks for more room".

## Proof (desktop build, CS_DEBUG_CAP prints the sum)

    bare village (no save)        capacity 110  (floor only)
    played save, keep 1 B5 A7 S7  capacity 270  - was 50, army uses 98
    TRAIN click                   queued: "training 1 / trainingentry 0 30.000 30.000"
    timer finishes                army 23 -> 24 infantry, queue empty
    restart mid-train             run 1 saved the queue at 30s; a second process read it, finished it,
                                  army 24 -> 25, queue empty
