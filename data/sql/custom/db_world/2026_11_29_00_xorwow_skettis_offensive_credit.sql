-- The Skettis Offensive (10879): the Avatar of Terokk, last of Defender Grashna's
-- waves, credited only its killer (action invoker) and only if that killer was a
-- player, so a kill by a pet, totem, bot or another party member gave the quest
-- holder nothing. Credit every player within 50 yards of the Avatar instead;
-- AreaExploredOrEventHappens skips anyone without the quest in progress.
UPDATE `smart_scripts` SET `target_type` = 18, `target_param1` = 50,
  `comment` = 'Avatar of Terokk - On Just Died - Quest Credit The Skettis Offensive (players within 50 yd)'
WHERE `source_type` = 0 AND `entryorguid` = 22375 AND `id` = 2;
