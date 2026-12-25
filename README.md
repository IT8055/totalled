<p align="center">
  <img src="Docs/page/banner.jpg" alt="TOTALLED. Crash. Chain. Cash in." width="100%">
</p>

<p align="center">
  <b>You have one car, one busy junction and absolutely no intention of stopping.</b><br>
  A voxel crash game made in Unreal Engine 5, with a very British sense of road safety.
</p>

<p align="center">
  <img src="Docs/page/totalled.gif" alt="A red coupe speeds down the High Street, hits a lorry at the junction, sets off a chain of explosions and then detonates" width="100%">
</p>

## The idea

Most driving games ask you to avoid the traffic. TOTALLED pays you to hit it.

Line up a run, put your foot down, and pile into rush hour as hard as you can. The whole place is built from little blocks and nearly all of it breaks: cars, buses, tankers, bridges, bank buildings, the bus shelter you did not mean to hit. Every scrap of damage has a price, and the bill is your score.

The traffic does the same thing on every attempt. So when a run goes wrong, you know what to try next, and "one more go" turns into an hour.

## How a run goes

| 1. Drive like you mean it | 2. Total everything | 3. Collect your winnings |
|:---:|:---:|:---:|
| <img src="Docs/page/drive.jpg" alt="Threading between a bus and a jump ramp at 118 mph"> | <img src="Docs/page/level_rush_hour.jpg" alt="An explosion at the Rush Hour junction with damage values popping up"> | <img src="Docs/page/results.jpg" alt="Results screen showing total damage and a gold medal"> |
| Near misses, wrong-side driving and cash fill your **risk bank**. Boost pads and ramps get you there faster, or higher. | Your car has to be **totalled** to start the crash. Then steer the wreck into tokens, and **detonate** it when the moment is right. | The camera tours the damage, the reels spin for your **multiplier**, and a medal drops. Probably not platinum. Not yet. |

## Five places to ruin

<table>
  <tr>
    <td width="50%"><img src="Docs/page/level_rush_hour.jpg" alt="Rush Hour level"><br><b>RUSH HOUR</b>, High Street into town<br>Foot down on the High Street. The lights are red.</td>
    <td width="50%"><img src="Docs/page/level_junction_nine.jpg" alt="Junction Nine level"><br><b>JUNCTION NINE</b>, Hollowfield Services, northbound<br>Mind the tanker. Then mind the bridge.</td>
  </tr>
  <tr>
    <td><img src="Docs/page/level_pier_head.jpg" alt="Pier Head level"><br><b>PIER HEAD</b>, Seafront roundabout, Brightsea-on-Sea<br>Hold your nerve down the front. Aim for the clock.</td>
    <td><img src="Docs/page/level_market_day.jpg" alt="Market Day level"><br><b>MARKET DAY</b>, Market cross, Little Puddleby<br>Get past the tractors. Then go to market.</td>
  </tr>
  <tr>
    <td><img src="Docs/page/level_freight_line.jpg" alt="Freight Line level"><br><b>FREIGHT LINE</b>, Dock Road level crossing, Port Brackmouth<br>Beat the freight to the crossing. Aim for the tank wagons.</td>
    <td><img src="Docs/page/replay.jpg" alt="Top-down replay camera over the junction"><br><b>ACTION REPLAYS</b><br>Watch it all again from seven cameras, from 0.1x to 2x speed, and save the good ones.</td>
  </tr>
</table>

## Eight ways to arrive

<p align="center">
  <img src="Docs/page/vehicles.jpg" alt="The eight vehicles: coupe, black cab, white van, ice cream van, double-decker bus, box lorry, motorbike and coach" width="100%">
</p>

| Vehicle | What it is like | How to unlock it |
|---|---|---|
| Coupe | Quick, tight and tough enough | Yours from the start |
| Black cab | Solid, handy, turns on a sixpence | Gold on Rush Hour |
| Double-decker bus | Slow to turn. Nothing stops it | Platinum on Rush Hour |
| White van | Some weight, some speed, no manners | Gold on Junction Nine |
| Box lorry | Nine tonnes of bad news | Platinum on Junction Nine |
| Ice cream van | Sugar rush: a boost that keeps going | Gold on Pier Head |
| Motorbike | Fast, tiny, breakable. Thread the gaps | Platinum on Pier Head |
| Coach | The last word in momentum | Platinum on every level |

## Also in the box

- **Skill shots** on every level, for people who like their chaos with a plan
- **Session and all-time high scores**, so a houseful of people can settle it once and for all
- **Three soundtracks and three sets of sounds**: pick whichever annoys you least
- **Full controller support**, and every button can be changed
- **Graphics presets and a proper options screen**

## Controls

| | Controller | Keyboard |
|---|---|---|
| Steer | Left stick | A / D or arrow keys |
| Accelerate | Right trigger | W or Up |
| Brake and reverse | Left trigger | S or Down |
| Boost | A or RB | Left Shift |
| Handbrake | X | Space |
| Restart the run | Hold View | Hold R |
| Pause | Menu | Esc |
| **After the crash** | | |
| Steer the wreck | Left stick | W / A / S / D |
| Detonate | A, once it is armed | Enter or Space |
| Slow motion | Left trigger | Left Shift |
| Full speed | Right trigger | Tab |

## Try it

There is no ready-made download here yet, so for now you build it yourself. You need Windows, [Unreal Engine 5.8](https://www.unrealengine.com/download) and Visual Studio with the C++ game development tools.

1. Clone this repository.
2. Double-click `Totalled.uproject`. Unreal will offer to build the missing module: say yes.
3. Close the editor and run `PlayTotalled.bat`, which starts the game in its own 1080p window.

The game is designed around 60 frames a second at 1080p on an RTX 3080. If it struggles, lower the graphics preset in the options.

## Under the bonnet

- Written in C++ for Unreal Engine 5.8, using its physics engine for the wrecks and debris
- Vehicles, buildings and street furniture are made of 15 cm blocks that really do come apart
- Each level is a readable JSON file in [Content/TotalledData/Levels](Content/TotalledData/Levels): roads, lanes, signals, traffic, people and scoring
- The models and sound effects come from Python scripts in [Tools](Tools)

## Credits

- Display font: [Bowlby One](https://fonts.google.com/specimen/Bowlby+One) by Vernon Adams, under the [SIL Open Font License](Content/TotalledData/Fonts/Display-OFL.txt)
- Music generated with ACE-Step 1.5, then cut into loops. Sound effects synthesised in Python
- Made with Unreal Engine. Unreal is a trademark or registered trademark of Epic Games, Inc. in the United States of America and elsewhere

No open-source licence has been chosen, so please ask before reusing the code or the art.

<p align="center"><i>Have fun, and please do not try any of this in a real car.</i></p>
