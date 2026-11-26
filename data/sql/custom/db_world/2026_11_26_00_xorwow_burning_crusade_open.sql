-- XorWoW: The Burning Crusade opens (2026-11-26). The level cap goes to 70 (MaxPlayerLevel in
-- worldserver.conf) and src/server/scripts/Custom/xorwow_expansion_lock.cpp opens Outland with it.
-- This is the data half: the Burning Crusade dungeons and raids (Map.dbc expansion 1) come out
-- of `disables`, so their entrances and the dungeon finder (normal, heroic, Random Burning
-- Crusade) open again. The Wrath rows from 2026_09_27_00_xorwow_expansion_lock.sql stay, and so
-- do the deleted Northrend boats. Read at worldserver startup (restart, not .reload). Idempotent.
DELETE FROM `disables` WHERE `sourceType` = 2 AND `comment` LIKE 'XorWoW level cap 60:%' AND `entry` IN
(269, 532, 534, 540, 542, 543, 544, 545, 546, 547, 548, 550, 552, 553, 554, 555, 556, 557, 558, 560,
 564, 565, 568, 580, 585);

-- Undo (closing it again): re-run the INSERT of 2026_09_27_00_xorwow_expansion_lock.sql.
