Thank you for playing this game.
Bilibili: @zyy_bug https://space.bilibili.com/1442395556
Github: https://github.com/zyy235/Project_Simulation
Discord: https://discord.gg/HNBjX6vjeS

Project: Simulation is an incremental game where you collect 
resources and progress. Each layer resets the one below it and is
paid for in a new currency; spend that currency on the permanent
upgrades of the layer above, then reset again from a higher base.

-----Pre-Prestige stage
Here, Amplifiers(A1-A8) produce Multipliers(M1-M8).
Your matter gain rate is based on the product of your
multipliers empowered to an amount.
Each Amplifier is worth 0.1 M/s, multiplied by a Buy Full Multiplier
which increases the M generation.

Purge resets your Items in order for an overall better multiplier.
Surge is the only way onto an Amplifier ladder. A column that has never been
bought can be surged instead: the whole ladder of that layer goes back to zero,
the surged column is bought to its maximum with everything the layer holds, and
every Tier below it is unlocked at once. Only its own layer pays and only its own
layer resets, so a Purge takes no Surge progress.
The first Prestige clears base Amplifier Surge progress and replays the opening;
Later Prestiges and Purges keep it.

Prestige is enabled after obtaining an A8. Doing it can decrease your
GIM. More matter means a further reduction, while less GIM is better for Matter production.
The first Prestige of a world is the exception: it hands the world over rather than
taking its magnitude away, so GIM keeps the value it started on and the page says what
the reset is for instead of what it costs.
After prestige once, Prestige Upgrades(PU) unlock. You can buy them to push your progress
further. Intensifiers are unlocked after prestige. PU1-PU4 take five levels each, and every
rung squares the price before it: init, init^2, init^4, init^8, init^16.

Buying a Prestige or Alpha Upgrade now also introduces Instability: the
purchase temporarily divides your final resource generation by
cost^(GIM/10) on the Prestige layer or cost^(AIM/10) on the Alpha layer.
The penalty recovers on its own at x0.95/s for Prestige and x0.975/s for
Alpha until it is back to x1, and it is no longer shown once the
magnitude drops below zero.

A new currency, Prestige Points(PP), is banked on every Prestige:
2^PP + 2^(log2(Raw Matter/s)^0.75) = 2^PP after. The Prestige confirm now
ends with "and raise Prestige Points to xxx". A "Prestige Points"
category under the Prestige Upgrades sells nine PP upgrades, PP1-PP9,
each with its own cost and gate. The pool and its nine cards stand on the
Prestige board, so the resets that sell it take them back too. Only the next
locked rung of that ladder is shown; the rest of the locked list stays off the
page.

Amplifiers, Ellighters and Intensifiers grow slowly past the softcap of
5,000 and cannot pass the hardcap at 10,000, which is always twice the softcap
start. The ceiling is a rule rather than a label: single buys, Buy Max, the M
key, a Surge that buys to the cap and the autobuyers all stop on the rung
below it, and the list on the Multiplier Breakdown page shows each rung the run
has met as its raw level and its softcapped effect.

Material Energy and Energy Upgrades (MEU) are available from the Matter
Production subtab. Produce Energy to turn Matter production into Material
Energy instead of Matter. Base formula is log2(Matter/s)^1.5 / 10.
Material Energy and MEU reset with the higher-layer resets.
Some rewards feed the pool on their own; when they do, the panel prints that
inflow beside the gain bracket in the colour of the pool number.

The How to play page closes with a glossary of the abbreviations used on screen,
grouped by the mechanic that owns them, and a group is only listed once the run
has met it.

The Multiplier Breakdown only lists systems you have unlocked. Formula
charts show Amplifier and Intensifier costs separately, use the real
Intensifier formula curve, snap hovered levels to tenths, zoom with the
mouse wheel and pan by dragging while the Y axis fits automatically. Autosave
no longer rewrites options or forces a disk commit every ten seconds, which
avoids the periodic save hitch; the launch-folder backup refreshes about
once a minute and on exit. MEU buy buttons preview the next level's exact
Matter/M-column effect, and Buy Max MEU plus the M key spend the available
Material Energy when the Matter M-key switch is on. Those previews are written to four
decimals, because the whole message of the ladder is its 0.025 step.

Energy Boost sits beside Multiplier Enhancement on the same subtab. Energy
Boost x opens at MEU Level 7+3x, steepens the Matter-per-MEU-level multiplier
from x1.125 to x(1.125+0.025x) and lets the column ladders start one level
earlier. It is paid for with the ladder: the MEU level and Material Energy go
back to the start and a Prestige reset runs without its reward. One effect is
only listed once it is worth more than x1.00. The panel prints the per-level
multiplier as what you have -> what the next Boost buys, the coming value in the
same green the MEU preview uses. A Purge empties the banked Boosts together with the
ladder; Ach. 33 is the reward that buys the exemption, so with it a Purge leaves the
Boost count standing.

The exponent of (M1 *...* M8) opens at 0.5 -- higher
with GIM, which lifts the start by the same figure -- and on the first five
hours of a run it climbs to 1.0, rewinding on a Purge or a Surge. After the
first Prestige the clock keeps it rising, 0.01 an hour to start with, and the
window closes on its cap in exactly fifty hours. Past 1.000000 the climb slows
itself by 2^exponent.

At a certain point, you can unlock Blocks. Blocks are powerful artifacts
that can power your progress significantly. They are generated once per Block
interval, and you can sell or sacrifice them for other boosts -- both buttons
are on the Block's own hover card, so a run without a keyboard can spend them.
A Block level is no longer rounded: a raw level of 3.4 mints a level 4 Block
four times in ten and a level 3 the rest of the time, which is why the page
prints the average it rolls rather than a single number. Counts print as whole
numbers, effects to six digits, and the inventory keeps the left column of the
page while the generation panel takes the rest.
A Block worn in the loadout leaves the inventory and lists its effect
beside the slot rather than in a hover card.
Augmenters are also powerful and they provide direct boosts; every level of
them also shortens the Block interval by 5%.

-----Alpha
So you have 1.8e308 matter and you're ready for performing an Alpha.
You then unlock a new tab "Alpha", which includes 3 subtabs:
Alpha Upgrades, Break Alpha Upgrades and Alpha Milestones.

Alpha Upgrades(AU) is where you spend Matter/Aeros/AP to buy
Alpha Upgrade Points(AUP), and you spend them on various upgrades that
helps you push the progress.

Alpha Milestones is where you check the milestones you have.
You unlock milestones by reaching certain Alpha, which can be obtained from
performing Alpha. Most of them are QoLs, and the autobuyer ones are the rule for
the whole automation layer: an autobuyer appears on its card and in
Options > Automation only once the milestone that owns it is complete, and it
buys nothing before then either. A new world therefore meets no autobuyer at all.

Break Alpha Upgrades(BAUs) are upgrades that are available after purchasing AU6-AU10 5 times.
By breaking Alpha, you can get more AP based on matter and many other factors
in one run. Three of them sit at the far end of that ladder: one makes Alpha
Matter a factor of the Block level, one opens the Alpha Blocks, and the last
buys a flat cut in AIM for the largest amount of AP that can be held at all.

At one point, you unlock another Amp./Int. System related to Alpha, and it,
like the Beta ladder above it, can be surged the same way.

Alpha Simulator is shown in Alpha > Alpha Simulator, which simulates 
the fall of drops. You can gain massive bonus from the Simulation, and hold the 
key to further progress. Its own milestones (SM) start at Simulation Level 3,
and a Zen Mode hides everything but the board.

-----Dimensions
Past 1.798e308 Matter a layer no longer grows: it is held at its threshold and
starts a Break. While a Break runs the layer cannot rise, and each Block that
spawns has a small chance -- shown per kind on the Dimensions page, and repeated
under the next-goal line on the Blocks page, but 0.00%
as soon as the Break is over -- of being a Dimensional Block instead of an
ordinary one. That chance stops at 99%: what would have run past it turns into
Replicanti instead, and each Block that comes out still carries the same chance
of producing another. Blocks stop being minted for a Dimension once its Break
already holds what it asks for.
Collecting the required number of them breaks the threshold, raises that
layer's Dimension by one and opens the next eight ladder positions: a Matter
Break brings A9-A16, I9-I16 and M9-M16, an Alpha Break brings AA9-AI16 and a
Beta Break BA9-BI16.

The Prestige tab keeps a Dimensions page for all of this, which opens the first
time Matter touches 1.798e308 and then stays. The Matter ladder's Dimension
heading button stays hidden until that reveal: the Dimension, the Dimensional
constant, the threshold and the Block chance of each of the three kinds, and one
cube figure per kind. A Break at Dimension X wants 10^X Dimensional Blocks, so
the figure is exactly that many cubes, ten to a row -- 10x1x1 at X 1, 10x10x1 at
X 2, 10x10x10 at X 3 -- and from X 4 the same three shapes come back with every
cube worth 1000 Blocks instead of one. A cube the progress has not reached is
only its border, and a filled one shimmers the way a Dimensional Block does.
The line above the tabs states the same Dimension and constants, and the figure in
it is a link: clicking it opens Prestige > Dimensions.

Each layer carries its own Dimensional constant, a measure of how far past the
double range its resource has gone. The constant of the layer that pays a price
empowers that price, so the Matter ladder answers to Matter's constant, the
Alpha ladder to Am's and the Beta ladder to Bm's; the Prestige-layer Upgrades
only feel its fourth root. M9 and above do not add to the Matter product --
they pay down the Amplifier and Intensifier standing in their own column, and an
extended Intensifier also reaches down into the eights below it, the base eight
included, the harder for standing further up, and lifts the finished product as
well. The upgrade pages group the ladder eight slots to a block, one block per
Dimension, and Shift+Clicking the heading of a block aims that page's buy keys
at the Dimension it names.

The three constants also add up, and what they add up to is a ladder of its own.
At a sum of 5 Dimensional Collapse divides the Block generation time by that sum,
and at 10, 15, 20 and 25 the four Expanse milestones walk the starting point of
the Amplifier softcap along /DC, /DC^0.5, no change, xDC^0.5 and xDC -- a layer
that has climbed far enough stops paying for its own slow lane, and a layer that
has barely climbed pays for it twice over.

Reaching a Dimension of 3 or more asks something besides Blocks: that layer's own
Interval Multiplier has to have been driven down first. Matter answers to GIM,
Alpha Matter to AIM and Beta Matter to BIM, and the Break is refused before any
Dimensional constant is spent if the multiplier has not been pushed low enough.

-----Beta
Beta resets everything below it and pays Beta Matter, Beta Points and
Beta Debris. From then on Beta Decay pulls Matter back toward 10 through
four steps, so production has to outrun the decay instead of simply
growing.

-----Time
Time Flux accrues on real time -- while the window is open, and past TFU4 while
it is closed -- and is spent from the Options page on a burst of speed. TFU1
unlocks the Time Canister: a band that starts with 1:00:00 inside it and carries
no ceiling. Its fullness is what multiplies Time Flux gain, by 1 + log2(hours),
and the canister also fills on its own account, at log2(hours) seconds per
second. TFU2 raises the Flux cap, TFU3 is Canister Flux -- the slider that pours
the pool into the canister -- and TFU4 keeps that pour running while the game is
closed; TFU2 itself never runs offline. The canister and the bars inside it are
drawn with no frame and no border, the animation carries the whole width even at
0:00:00, and the exact figure is printed underneath.

-----Condense
Achievement 101 opens the sixth layer, which is the answer to a Beta Matter of
e1.000e10. Energy condenses out of Beta Matter, Virtual Energy and Virtual
Matter come out of Energy, and the Condense Matter they leave behind buys the
eighth-rung Amplifier, Alpha and Intensifier ladders of its own (CM, CA, CI) --
same shapes, same Surge rules, same extended columns past the eighth. Ten
syntheses turn Virtual Energy and Virtual Matter into the World Model: create a
Universe with 1e6 Virtual Energy, 10000 Atoms and 100 Virtual Matter, fill it
with Nebulae, and let the Nebulae form Stars, which pay Light. Light empowers the
Prestige and Alpha Fragment banks, and Nebula Points and Light each run an
upgrade list of their own (CUN, CUL). Condense Instability Magnitude is the
layer's own interval multiplier, and the Wave it reads is the fourth Dimensional
constant.

-----Mind
Two figures move in secret, tracked long before either is shown: Sanity, which never
rises above 1, and Insanity, which starts at -1. Left alone, Sanity drifts back toward 1.
Three things push it down instead -- more than thirty button presses in the last minute,
the exponent still climbing an hour into a run, and repeating the same actions in a cycle
long enough to look like one. Both keep changing while the window is closed.
Story 1 is the only way in: it asks for Alpha to be unlocked and an Insanity of 10, and it
pays a single reward, the Sanity Trials subtab under Achievements. A Trial is entered on
purpose from its own card and can be left again. Trial 1 performs an Alpha reset on the way
in, switches off every achievement bonus and every mechanic from Alpha upward, holds the
exponent at 0.5, and turns Block generation into one Block per 1,000.00 Prestige Points
gained; its goal and its pay are the same act, reaching Alpha again. Clearing it opens The
Universal Hypothesis beside it. Progress there generates Universal Anomaly per second, the
anomaly banks pending Universal Formula on each Prestige and Alpha, and the two pools buy
the Universal Anomaly upgrades and the Universal Theorems. Universal Instability climbs out 
of the best anomaly Universal Instability Points reached.

-----Imagination
Story 1 -- the Blocks system opening -- unlocks the Imagination, and the top bar grows by
half its height to say so, easing down over two seconds on the frame of the purchase. Its
band reads "Enter the Imagination Realm." and a separator
wipes up the screen into a white realm that holds Thought, Options, Achievements and -- from
the third Layer onward -- an "Img. Upgrade" tab in the slot the Prestige button holds outside;
"Snap back to reality." leaves again the same way. The band is a click target only where it is
clear of the tab row, so pressing a tab opens the tab. Inside, Data and Memory are produced by
up to four Layers, each Layer a ladder of Nodes, Memory manipulation and Thought Power, and
Imagination Power is read off the Power figures of the Layers held. Each buy button names the
ladder it buys, because the three cards of a Layer sit side by side and a bare "Buy 1" would not
say which one it spends on. Under Memory/s a board-wide Buy Max spends the whole
realm at once, Nodes first in each Layer because they are what grows the two pools
the other two ladders pay from. Regeneration sells the
realm's ladders for a permanent bonus to Memory and to its manipulation, the way a Purge sells
the Amplifiers outside it, and once the 3-Alpha milestone is held it adds a Data bonus as well;
the Layers and the Imaginary Upgrades stand through it. Rebirth (1) to (3) sell the whole run,
the Regeneration bank and the upgrades with it, and buy only the next Layer -- each one priced
far above the last, and entering already holding its first Nodes. The six Imaginary Upgrades, opened by the
second Rebirth, are the only part of the realm that pays back into the real game: they lift
Material Energy, Prestige Points and Alpha Points and speed up the Sanity and Insanity
clocks, and two of them open the realm's own Memory and Power upgrades.

Current goal is to reach the world's limit.

-----Options
The Options tab picks the language (English, Chinese, Japanese, French) and the background
theme: "Default" plus six named ramps, each a vertical gradient the whole screen is painted
from. Theme 6 runs dark blue at the top through pink, red, orange and yellow and settles into
dark purple at four fifths of the height, staying there to the bottom. The Imagination Realm
has its own, shorter theme picker of four choices, and it never inherits the one set outside.
Both settings survive a restart; they live in the options file beside the language, not in the
save. The save section follows the theme and the music rather than leading them, and it carries an
"Export Save into" field: point it at a folder, press Write, and the current progress is copied out
as its own file without anything else being touched. Several pages fold -- the Visual settings, the
whole Time Flux block, the Prestige Upgrade and Prestige Point ladders, each Imagination Layer, and
the Beta Debris power list -- so a page can be read without walking past everything it holds, and a
fold hides its contents only, never the figure the heading quotes.

-----Hotkeys
A + 1: Buy Amplifier 1 (etc.)
E + 1: Buy Ellighter 1 (etc.)
I + 1: Buy Intensifier 1 (etc.)
P + 1: Buy Prestige Upgrade 1 (etc.)
M: Buy all
Caps + P: Prestige once.
Caps + A: Alpha once.
Ctrl + Tab + 1: Buy Max Amp. Aeromagnifier.
Ctrl + Tab + 2: Buy Max Int. Aeromagnifier.
Ctrl + Tab + 3 / 4: Buy Max the Alpha Amp. / Int. Aeromagnifier.
Ctrl + A + 1-8: Buy Max Alpha Amplifier 1-8.
Ctrl + B + 1-8: Buy Max Beta Amplifier 1-8.
Ctrl + Shift + A + 1-8: Buy Max Alpha Intensifier 1-8.
Ctrl + Shift + B + 1-8: Buy Max Beta Intensifier 1-8.
Ctrl + A + M: Buy Max every Alpha Amplifier and Intensifier.
Ctrl + E: Swap Matter production for Energy production. The button on the Matter page
carries the same hint, and it reads as a press rather than a held key, so one tap flips
the pool and the next flips it back.
Ctrl + I: Shift between Reality and the Imagination Realm. Read the same way, and a second
tap is refused while a shift is still running, so it never interrupts one mid-flight.
Buy Max, "M" and Max All walk the whole opened ladder, so once a Break has been
made they reach A9 and above, AA9 and above and BA9 and above in the same pass.
Every Production subtab also carries a "Max Buy here" switch beside its own max
button: turned off, that subtab's Buy Max buttons fall back to single purchases
and the M hotkey walks past its ladder without spending in it. The Autobuyers
keep buying either way, and the switches are not part of the save.
Shift+Click the heading of a Dimension block on an upgrade page to aim that
page's keys at it: with Dimension 2 selected, A + 1 buys A9 and Ctrl + A + 1
Buy Maxes AA9. The heading of the selected block shows which keys it answers to.
Shift + 1: Buy Tier 1 Drop. (In Alpha Simulator.)
Shift + Enter: Activate Time Flux. (On the Options page.)
Shift + Left / Right: Cycle the top tabs.
Arrow keys, Tab and Enter: Navigate the widgets of the current tab.