"""Controller recording for the English 600 AD route, following truce.inputs.

One row starts at an absolute update. Each key lasts for the number of
updates after it. U D L R move, X confirms, Z cancels, S opens the menu.
Wait releases the keys. Tap presses X for three updates every fifteen.
Start confirms a name on the controller. Flee holds both shoulders.
"""


def after_gate(press):
    keys = {'U': '26', 'D': '28', 'L': '25', 'R': '27', 'X': '58', 'Z': '5A', 'S': '53'}

    def play(frame, sequence):
        for move in sequence.split():
            key = move.rstrip('0123456789')
            duration = int(move[len(key):])
            if key == 'Tap':
                for tick in range(frame, frame + duration - 2, 15):
                    press(tick, 'key=58')
            elif key == 'Start':
                press(frame, 'controller=0,80', 'controller=0,0', duration)
            elif key == 'Flee':
                press(frame, 'key=51 key=57', length=duration)
            elif key != 'Wait':
                press(frame, 'key=' + keys[key], length=duration)
            frame += duration

    # Land, cross the bridge and take the ladders out of Truce Canyon.
    play(28200, 'Tap3700')
    play(31990, 'X3 Wait7 L184 U144 L150')
    play(32490, 'Tap2500')
    play(35000, 'L70 D60 L24 D49 L27 D64 L45 D180 R165 D24 R24 D90')

    # Cross the overworld and take the eastern path through Guardia Forest.
    play(35900, 'D24 L16 D72 L40 D24 L56 U24 L48 U22 X3')
    play(36440, 'U88 R16 U128 R144 Tap4200')
    play(42020, 'R40 U96 R104 U115 L288 U46 L170 U154 R166 U144')

    # The guards, the east staircase and the first visit to the Queen’s room.
    play(43400, 'U36 X3 Wait88 U156')
    play(43690, 'Tap2100')
    play(45920, 'U334 R96 U404 R24')
    play(46850, 'U24 R22 Wait50 U20 R23 Wait48 U18 R22')
    play(47220, 'D50 L32 D160 Tap510 D80')
    play(48090, 'L192 U260 Tap110')
    play(48740, 'L31 U49 Tap3960')

    # Leave with Lucca after the flashback. Return through the forest.
    play(52930, 'D82 R32 D206 R176 U172 R32 U107')
    play(53750, 'L24 Wait58 U20 L24 Wait60 U20 L24 Wait60 U20 L24')
    play(54150, 'D386 L96 D365 Tap3100')
    play(58340, 'Tap3100')
    play(61630, 'D358 L96 D398')
    play(62630, 'D36 X3')
    play(62830, 'X3')
    play(63030, 'D40 L174 D150 R170 D62 R288 D114 L104 D90 L154')
    play(64500, 'Tap3800')
    play(68430, 'L106 D238')

    # Heal in the nave, inspect the glint and fight the Naga-ettes.
    play(68980, 'D24 L16 D32 L64 U80 Wait12 X3')
    play(69420, 'U320')
    play(69880, 'S3 Wait88 R3 Wait28 X3 Wait45 D3 Wait15 Tap174 Wait34 Z3 Wait20 Z3 Wait20 Z3 Wait30 Z3')
    play(70500, 'L86 Tap345')
    play(71020, 'R67 D24 Tap8490')
    play(79730, 'Tap4400')

    # Accept Frog’s name and play the organ to reveal the passage.
    play(84330, 'Start3 Wait57 Start3 Wait57 Start3 Wait57 Tap400')
    play(85130, 'L80 U90 X3')
    play(86130, 'R156 U74')

    # Take the right stair into the central gallery.
    play(86740, 'U180 L124 Flee890')
    play(88130, 'S3 Wait88 R3 Wait23 R3 Wait23 X3 Wait45 D3 Wait24 D3 Wait24 Tap130 '
                'Wait48 D3 Wait20 Tap125 Wait60 Z3 Wait30 Z3 Wait30 Z3 Wait30 Z3 Wait30 Z3')
    play(89080, 'L95 U200 Tap560 Flee1350')
    play(91430, 'Tap5730')
    play(97330, 'U352 Flee1160')
    play(99130, 'U220')

    # Walk the perimeter. Throw the west and east switches.
    play(99730, 'U123 L168 D152 L66 U403')
    play(100580, 'U290 X3')
    play(101000, 'Flee1150')
    play(102330, 'R40 U55 X3 Wait110 D30 L40 U208')
    play(102930, 'D18 R140 Flee1310')
    play(104530, 'R417 D206 L40 U50 X3')
    play(105550, 'Flee1280')
    play(107030, 'R82 D190 L40 U50 X3')

    # Fight through the right-hand corridor and climb back to the middle.
    play(107680, 'D34 R40 D362 L70 U164')
    play(108450, 'S3 Wait88 R3 Wait23 R3 Wait23 X3 Wait45 D3 Wait24 D3 Wait24 Tap130 '
                 'Wait48 D3 Wait20 Tap125 Wait60 Z3 Wait30 Z3 Wait30 Z3 Wait30 Z3 Wait30 Z3 L170 U239')
    play(109800, 'U100 L80 U38 X3')
    play(110350, 'Z3 Wait20 U3 Wait20 X3 Wait75 D3 Wait80 Tap4990')
    play(115730, 'U43 L79 U70 X3')
    play(116730, 'D37 R80 D169 L168 D157 L72 U554 R240 U150')
    play(118360, 'Flee1210')
    play(119730, 'U185 R240 U147')
    play(120626, 'S3 Wait88 R3 Wait23 R3 Wait23 X3 Wait45 D3 Wait24 D3 Wait24 Tap130 '
                 'Wait48 D3 Wait20 Tap125 Wait60 Z3 Wait30 Z3 Wait30 Z3 Wait30 Z3 Wait30 Z3 D49 L40 D350')
    play(122026, 'L70 U164 L170 U158')
    play(123272, 'Flee1180 Wait80 L68 U136 L170 U194')

    # Clear the spike room with Fire Whirl. Take the sword and use the organ.
    play(125328, 'D55 L38 U161 L169 U160')
    play(126794, 'D3 Wait20 X3 Wait75 D3 Wait80 Tap3530')
    play(130910, 'U44 R73 U74 Tap310')
    play(131910, 'X3 Wait44 D35 L152 U60 X3')

    # Collect a Shelter, equip Frog and loop back to the northern door.
    play(133210, 'D37 R80 D170 L280 U32 X3 Wait87 X3')
    play(134260, 'S3 Wait91 X3 Wait52 D3 Wait35 D3 Wait35 Tap180 Wait45 Z3 Wait30 Z3 '
                 'Wait30 Z3 Wait30 Z3 Wait30 Z3')
    play(135120, 'R112 D160 L72 U554 Flee1810')
    play(138006, 'S3 Wait88 R3 Wait23 R3 Wait23 X3 Wait45 D3 Wait24 D3 Wait24 Tap130 '
                 'Wait48 D3 Wait20 Tap125 Wait42 D3 Wait20 Tap145 Wait61 Z3 Wait30 Z3 Wait30 Z3 Wait30 Z3 Wait30 Z3 U184 R240 U150')

    # Fight in the passage to learn X Strike. Rest at the save point.
    play(140052, 'U382 Tap5340')
    play(146248, 'L25 D200 Tap3900')
    play(150604, 'U250 L49 D8 Wait40 S3 Wait88 R3 Wait28 X3 Wait45 D3 Wait18 D3 Wait18 D3 '
                 'Wait15 Tap174 Wait34 Z3 Wait20 Z3 Wait20 Z3 Wait30 Z3 Wait180 R72 U95')

    # Approach the altar. Use X Strike twice against Yakra.
    play(152290, 'Tap500 U176 Tap1850')
    play(155886, 'X3')
    play(156302, 'D3 Wait10 X3 Wait30 D3 Wait11 D3 Wait13 Tap6270')
    play(162758, 'D3 Wait10 X3 Wait30 D3 Wait11 D3 Wait13 Tap1170')
    play(164274, 'Tap3850')

    # Open the Chancellor’s chest, meet Leene and return to the throne room.
    play(168370, 'U56 L72 U36 X3 Tap700')
    play(169466, 'D80 R72 D165 Tap3460')

    # Revisit the east tower and trigger Marle’s return by the bed.
    play(173462, 'D40 R96 U404 R24 Wait88 U24 R22 Wait50 U20 R23 Wait48 U18 R22')
    play(174558, 'D50 L32 D175 L176 U246')
    play(175454, 'D23 L4')
    play(176524, 'Tap3650')
