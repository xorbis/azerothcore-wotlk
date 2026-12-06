-- XorWoW: the Adamantite Shell Machine dispenses 1000 shells per charge instead of 200
-- (src/server/scripts/Custom/xorwow_adamantite_shell_machine.cpp). Idempotent.
DELETE FROM `spell_script_names` WHERE `ScriptName` = 'spell_xorwow_adamantite_shell_machine';
INSERT INTO `spell_script_names` (`spell_id`, `ScriptName`) VALUES
(45171, 'spell_xorwow_adamantite_shell_machine');
