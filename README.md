# Puyo Puyo Tetris Ultra TAS

| Game | Score | TAS file | Playback |
|---|---:|---|---|
| Puyo Puyo Tetris (Steam) | 312,255 | [CE24](ppt1/CE24) | [MinusKelvin/ppt-tas](https://github.com/MinusKelvin/ppt-tas) with `ppt-tas.exe < ppt1/CE24` |

## Puyo Puyo Tetris 2 correction

The three 322,989-point movies previously listed here used consecutive bags from a supplied internal RNG state. Offline solo Ultra initializes the player RNG differently. For all three movies the predicted queue diverges at piece 15. We have withdrawn these movies and the score from the standard solo Ultra results. This correction does not affect PPT1.

No replacement PPT2 score has been verified. The [PPT2 player](ppt2-player/) now expects a replay seed. Rebuild it before use. Old movies cannot be converted by changing the header alone.

## Credits

Routes were found with a custom search built on the perfect-clear databases and scoring model of
[MinusKelvin/ultra-tas](https://github.com/MinusKelvin/ultra-tas).
The original TAS input format comes from [MinusKelvin/ppt-tas](https://github.com/MinusKelvin/ppt-tas).
