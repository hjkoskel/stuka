# Historical facts in Stuka

Every historical statement the game makes, where it is made, and how well
it stands up. The game's texts live in:

- `data/campaign.txt`: chapter intros and the ending, shown in the game
- `data/briefings/*.txt`: mission briefings, shown in the game
- `data/missions/*.txt`: the `title`/`date` (shown) and the `# History:`
  comments and in-game `message` lines
- `data/planes.txt`, `data/units.txt`: comments on the aircraft and units;
  the aircraft notes in the selection dialog are in `src/flight.c`

Status:

| Mark | Meaning |
|---|---|
| **OK** | supported by the sources below |
| **PARTLY** | broadly right, but a detail is unsupported or the sources disagree |
| **WRONG** | contradicted by the sources; should be corrected |
| **UNVERIFIED** | no source found either way |
| **GAME** | a game scenario: invented, but set in a real battle |

The sources are mostly Wikipedia and secondary popular history, checked
in December 2026. A claim marked OK is no stronger than its source. The
numbered sources are listed at the end.

The missions themselves (a particular raid, a given number of tanks or
guns, an exact time of day) are invented. What is checked here is the
history they are set in.

---

## 1. The campaign (`data/campaign.txt`)

| Claim | Where | Status | Notes and sources |
|---|---|---|---|
| Germany invaded the Soviet Union on 22 June 1941 | Ch. 1 intro | OK | Common knowledge |
| The Soviet air force was caught on its airfields in the first days | Ch. 1 intro | OK | Common knowledge; some 1,200 Soviet aircraft were lost on the first day |
| Autumn rain, then frost; the drive on Moscow stopped at the gates of the city | Ch. 2 intro | OK | [7] |
| The Soviet counter-offensive began in December 1941 | Ch. 2 intro | OK | It began on 5–6 December 1941 [5] |
| The summer offensive of 1942 reached the Volga; Stalingrad was fought over street by street and factory by factory | Ch. 3 intro | OK | Common knowledge |
| At Kursk "the last great German offensive in the east" | Ch. 4 intro | PARTLY | Usually called the last *strategic* offensive in the east. Smaller offensives followed, the largest being Lake Balaton, March 1945 |
| The Ju 87G-1 carries two 37 mm cannon instead of bombs | Ch. 4 intro | OK | [11] |
| The Red Army attacked Finland on the Karelian Isthmus on 9 June 1944 | Ch. 5 intro | PARTLY | 9 June was the 13th Air Army's opening air strike and the artillery preparation. Wikipedia gives 10 June for the main ground assault [3][4] |
| Viipuri was taken on 20 June 1944 | Ch. 5 intro, 5-01 | OK | [3] |
| Mannerheim asked Germany for help | Ch. 5 intro | OK | [1] |
| A battle group under Oberstleutnant Kurt Kuhlmey flew in to Immola | Ch. 5 intro | OK | It reached Finland on 12 June and landed at Immola on 17 June [1] |
| Its units: Ju 87D-5s of I./SG 3, Fw 190s of II./JG 54 and I./SG 5 | Ch. 5 intro | PARTLY | I./SG 3 had 33 Ju 87D-5s at Immola, and II./JG 54 had Fw 190A-6s. **I./SG 5 (Fw 190F-3/F-8) was based at Alakurtti in the far north, not at Immola.** A reconnaissance flight, I./NAGr 5 (Bf 109G-8), was also part of it [1] |
| Some 70 aircraft | Ch. 5 intro | OK | "some 70 airworthy aircraft" [1] |
| It fought for five weeks with the Finnish Air Force at Tali, Ihantala and Vuosalmi | Ch. 5 intro | OK | Immola, 17 June to 23 July 1944 [1][2] |
| "against an enemy with more than ten times as many aircraft" | Ch. 5 intro | PARTLY | Not stated in any source; it is worked out from them. The 13th Air Army had 817 aircraft on 9 June 1944 [3], against some 70 for Kuhlmey: about 12 to 1. The Finnish Air Force fought alongside the Germans, so the odds in the air as a whole were lower |
| The Ju 87D-5 is heavier and faster than the B-2, with 20 mm cannon in the wings | Ch. 5 intro | OK | Two MG 151/20 replaced the wing MG 17s [12] |
| The Finnish line held at Tali-Ihantala and Vuosalmi | Ending | OK | [3][2] |
| In mid-July the Red Army began moving troops away from the Isthmus | Ending | OK | The Stavka ordered it on 12 July, and armour was moved from 15 July [4] |
| Kuhlmey left Finland on 23 July 1944 | Ending | OK | "The majority of the aircraft of the unit left Finland on 23 July". I./SG 5 stayed until 13 August [1] |
| Some 2,700 sorties, 41 aircraft and 23 pilots lost | Ending | OK | "some 2,700 missions", "lost 41 of its aircraft", "23 pilots killed and 24 wounded" [1] |
| Finland made an armistice with the Soviet Union in September 1944 | Ending | OK | Ceasefire on 4–5 September; the Moscow Armistice was signed on 19 September 1944 (common knowledge) |
| The Red Army reached Berlin in 1945; the war in the east cost tens of millions of lives | Ending | OK | Common knowledge |

## 2. The missions

### 1-01 Airfield at Dubno, 26 June 1941

| Claim | Status | Notes |
|---|---|---|
| A Soviet tank counter-attack at Dubno in late June 1941 | OK | The battle of Dubno–Brody, 23–30 June 1941 (common knowledge) |
| I-16s on a forward field airstrip | GAME | Plausible: the I-16 was the most common Soviet fighter in 1941 |

### 1-02 The Road to Minsk, 28 June 1941

| Claim | Status | Notes |
|---|---|---|
| Soviet columns falling back east of Minsk, with T-26s | GAME | Minsk fell on 28 June 1941, and the T-26 was the most common Soviet tank of 1941. The column itself is invented |

### 2-01 Railway Station at Vyazma, 4 October 1941

| Claim | Status | Notes |
|---|---|---|
| "The armies in the Vyazma pocket are being supplied by rail" | **WRONG** | Operation Typhoon began on 2 October 1941. The Vyazma pocket closed on about 7 October; Wikipedia gives 10 October [5][6]. On 4 October there was no pocket yet. Fix: set the mission on 8–10 October (a pocket supplied by rail is then unlikely too), or make it "the railway bringing up reserves to the Vyazma front" on 4 October |
| 85 mm and 37 mm flak | OK | Both the 52-K (85 mm) and the 61-K (37 mm) were in service in 1941 |

### 2-02 Rail Junction at Klin, 7 December 1941

| Claim | Status | Notes |
|---|---|---|
| The Soviet counter-offensive before Moscow has begun | OK | 5–6 December 1941 [5] |
| Soviet trains bring troops through the junction at Klin | **WRONG** | The Germans took Klin on 23 November 1941, and it was in German hands until the Red Army retook it on 15 December [7]. On 7 December Klin was a German-held town, close to the front. Fix: move the mission to a junction behind the Soviet lines (Dmitrov or Zagorsk, on the lines that brought up the 1st Shock Army), or keep Klin and make the targets German rail traffic, which doesn't suit a Stuka mission |

### 3-01 The Tractor Factory, Stalingrad, 5 October 1942

| Claim | Status | Notes |
|---|---|---|
| Workers still repairing tanks in the tractor works | OK | The Stalingrad Tractor Factory built and repaired T-34s during the battle [8] |
| The factory district by the Volga | OK | The great German assault on the tractor works began on 14 October 1942, with over 2,000 sorties of Luftflotte 4 [8]. 5 October fits the fighting before it |

### 3-02 The Volga Crossing, 14 October 1942

| Claim | Status | Notes |
|---|---|---|
| The defenders were reinforced across the Volga every night | OK | Common knowledge; the 62nd Army was supplied by boat and barge from the east bank |
| Guns on the east bank covered the river | OK | The Soviet artillery stood on the east bank |

### 4-00 The Pakfront at Cherkasskoye, 5 July 1943

| Claim | Status | Notes |
|---|---|---|
| 5 July 1943 was the first day of Operation Citadel | OK | Common knowledge |
| Grossdeutschland, with the 3rd and 11th Panzer Divisions of XLVIII Panzer Corps, attacked the 67th Guards Rifle Division at Cherkasskoye | OK | [9] |
| The Soviet "Pakfront": dug-in anti-tank guns holding their fire until the tanks were close, with tanks dug in behind | OK | [9][13] |
| Cherkasskoye fell in the evening, at a heavy cost in tanks | PARTLY | The Germans entered the village late in the evening, and it was cleared the next morning [9]. The Panthers lost many tanks in a minefield that day |
| VIII Fliegerkorps flew its Stukas over the attack, covered by JG 52's Bf 109 Gs | OK | [13] |
| Il-2s first dropped the new PTAB anti-tank bomblets at Kursk from 5 July 1943 | PARTLY | Kursk was the PTAB's first large-scale use. The 5 July date rests on one source [13] |
| German tanks in dark yellow; a red panel on the deck | OK | Dunkelgelb was the base colour from February 1943. The air-recognition panel (a flag or panel on the deck) was standard |
| ZiS-3 guns in the Pakfront | PARTLY | The Pakfronts at Kursk had both 45 mm and 76 mm (ZiS-3) guns, and many mines. The game keeps only the ZiS-3 |

### 4-01 Tank Hunt at Kursk, 8 July 1943

| Claim | Status | Notes |
|---|---|---|
| "Soviet armour has broken through north of Prokhorovka and is driving on our lines" | PARTLY | Soviet tanks counter-attacked from 6 July onward. On 8 July the German front was still south-west of Prokhorovka, which II SS Panzer Corps reached on 11 July, so "north of Prokhorovka" does not fit that day. Fix: "south-west of Prokhorovka", or just "on the southern face" |
| The Ju 87G-1 at Kursk | OK | Rudel's anti-tank flight's first action [11][13] |
| "Twelve rounds per gun" | PARTLY | The sources disagree. Six per gun (the magazine) is often given; the War Thunder wiki and migflug give 12 [11][13]. The game uses 12 (it used 6 before) |
| A shell through the T-34's front only very close; its engine deck is thin | OK | The 37 mm tungsten-core round could not pierce the 45 mm sloped glacis, so attacks went for the rear and the engine deck |

### 4-02 The Tank Field at Prokhorovka, 12 July 1943

| Claim | Status | Notes |
|---|---|---|
| T-70s and T-34s in front, assault guns and a KV-1 behind | OK | The 5th Guards Tank Army had about 500 T-34s and 270 T-70s. XXIX Tank Corps also had one KV-1 and SU-122s [10] |

### 5-01 Fuel Trucks at Tali, 28 June 1944

| Claim | Status | Notes |
|---|---|---|
| From 25 June the 21st Army attacked north-east of Viipuri at Tali, towards Portinhoikka and Ihantala | OK | [3] |
| Kuhlmey flew from Immola from 17 June | OK | [1] |
| 28 June "was one of the heaviest days of the battle" (comment) | UNVERIFIED | Wikipedia calls 29 June "the hardest and worst day for the Finns" [3] |
| "Finnish accounts say the Germans went above all for the fuel trucks" (comment) | UNVERIFIED | No source found |
| La-5s patrolled the front | OK | The La-5 was the most common Soviet fighter type on the Isthmus [14] |

### 5-02 Two Minutes to Four, Ihantala, 3 July 1944

| Claim | Status | Notes |
|---|---|---|
| The Finns knew the 21st Army would attack at 04:00 on 3 July | OK | A radio message intercepted on 2 July gave the time of the 63rd Guards Rifle Division and 30th Tank Brigade's attack [3][15] |
| About 40 Finnish and 40 German bombers hit the start positions two minutes before | OK | [3][15]; ww2db gives 03:58 |
| The Finnish artillery fired "over 12,000 rounds" (comment) | **WRONG** | Wikipedia (from a popular history) says 250 guns fired 4,000 shells [3]. Fix the comment |
| The attack went in all the same and was held | PARTLY | Sources say the attack never got out of its start positions [15]. The game has it go in all the same |
| The 13th Air Army had some 235 Il-2s on 9 June 1944 (comment) | OK | "817 aircraft (including e.g. 235 Il-2s and 205 fighters)" [3] |

### 5-03 The Vuoksi Crossing, Vuosalmi, 9 July 1944

| Claim | Status | Notes |
|---|---|---|
| The 23rd Army attacked the Äyräpää ridge from 4 July and drove the Finns back across the Vuoksi | OK | Heavy fighting for the ridge from 4 July; the Finns withdrew to the north bank on 9 July [2] |
| It crossed the river at Vuosalmi on 9 July 1944 | OK | 115th Rifle Corps [2] |
| "behind 8,000 shells" | **WRONG** | Wikipedia: on 9 July "30,000 (Soviet forces)" artillery and mortar rounds, the most of the battle [2]. Fix: "behind some 30,000 shells" |
| A smoke screen, about 150 aircraft, hundreds of boats and rafts | UNVERIFIED | Not in [2]. A crossing under smoke in many boats is likely, but the numbers are unsourced |
| 32 Stukas of Kuhlmey attacked the artillery at Äyräpää | UNVERIFIED | No source found |
| Finnish fighters shot down 22 Soviet aircraft over the crossing (comment) | UNVERIFIED | No source found |
| A bridgehead about 7 km wide and 2.5 km deep (comment) | UNVERIFIED | Wikipedia says only "a minor bridgehead" [2] |
| The Finnish 2nd Division held the north bank | OK | 2nd Division (Martola, later Blick), III Corps [2] |
| The line held there until the armistice | OK | [2] |

## 3. Aircraft

Specifications are taken from standard references (the Wikipedia articles
on each type). The game's top speeds are near-ground figures, within
about 10 per cent.

| Claim | Where | Status | Notes |
|---|---|---|---|
| Ju 87B-2: the dive bomber with the siren ("Jericho trumpet") | notes | OK | |
| Ju 87D-5: Jumo 211J, 1,420 hp; heavier and better armoured; two MG 151/20; the siren usually removed | planes.txt | OK | [12] |
| Ju 87G-1: no bombs, two 3.7 cm BK 3.7 | notes | OK | [11] |
| Bf 109 E-7: the fighter-bomber of 1941, an SC 250 under the fuselage | planes.txt | OK | |
| Bf 109 G-6: the most built Bf 109, its 13 mm MG 131s under bulges on the cowling | planes.txt | OK | |
| Bf 109 K-4: the last Bf 109, a 30 mm MK 108 | notes | OK | |
| Fw 190 A-8: four 20 mm cannon | notes | OK | |
| Fw 190 F-8: the armoured ground-attack Fw 190 that replaced the Ju 87 in 1944 | planes.txt | OK | The Schlachtgeschwader converted from the Ju 87 to the Fw 190F during 1943–44 |
| Fw 190 D-9 "Dora": long nose, Jumo 213 in-line engine | planes.txt | OK | |
| Me 262 A-1a: two Jumo 004 jets, four 30 mm | planes.txt | OK | |
| Me 262 A-2a "Sturmvogel": fighter-bomber, two SC 250, two guns | planes.txt | OK | |
| I-16: agile, slow, the fighter of 1941 | README, design doc | OK | |
| Yak-1: from 1941 | README | OK | |
| La-5: "1943" | design doc §6.3 | PARTLY | In service from summer 1942 and common by 1943. The README says 1943 too |
| La-7: summer 1944, "three 20 mm guns" | planes.txt | PARTLY | Introduced in June 1944, first combat trials in mid-September 1944 [16]. Most La-7s had two 20 mm ShVAK; three B-20s came only in later series |
| Yak-3: summer 1944, the most agile fighter at low altitude, a match for anything below 4000 m | planes.txt | PARTLY | Reached the front in summer 1944 [17]. "The most agile" is a common claim, not a measured fact |
| Il-2M3: two crew, armoured tub round engine and crew, two 23 mm, bombs, a 12.7 mm gun facing back | planes.txt | OK | VYa-23 cannon and a UBT 12.7 mm machine gun |

## 4. Ground units (`data/units.txt`)

| Claim | Status | Notes |
|---|---|---|
| T-70: light tank, thin armour, 45 mm gun | OK | |
| SU-122: an assault gun on the T-34 chassis | OK | |
| ML-20: 152 mm gun-howitzer, the artillery of the river crossings | OK | |
| ZiS-3: 76 mm divisional gun, used in the anti-tank role | OK | |
| Panzer IV Ausf. H: the long 7.5 cm gun outranges a T-34's | PARTLY | The KwK 40 L/48 pierced more armour at long range than the T-34's 76 mm F-34. "Outranges" simplifies that |
| StuG III Ausf. G: low, thick in front | OK | 80 mm front |

## 5. Facts stated in the La-7, Yak-3 and Il-2 change (not in the game)

| Claim | Status | Source |
|---|---|---|
| A Soviet order of battle for the Isthmus in June 1944 lists LaGG-3, La-5, Yak-1, Yak-7 and Yak-9 fighters, and no La-7 or Yak-3 | PARTLY | A forum transcription, not a primary source [14] |
| La-7 first combat trials in mid-September 1944, 63rd Guards IAP, 1st Baltic Front | OK | [16] |
| Yak-3s of the 66th IAP were in combat over Riga on 17 September 1944 | OK | [17] |
| La-7s and Yak-3s flew over Courland in 1944–45 | PARTLY | 3rd Air Army fighter units flew the La-5 and La-7. The Yak-3 in Courland itself is not confirmed [18] |

## 6. Corrections to make

Corrections the game needs, in order of importance. None of them has
been applied yet.

1. **2-02 Klin**: Klin was German-held on 7 December 1941. Move the
   target or change the date and premise.
2. **2-01 Vyazma**: there was no pocket on 4 October 1941. Change the
   date or the wording.
3. **Ch. 5 intro**: I./SG 5 flew from Alakurtti, not Immola. Say "the
   Ju 87D-5s of I./SG 3 and the Fw 190s of II./JG 54".
4. **5-03 briefing**: "8,000 shells" should be some 30,000. Mark the 150
   aircraft and the 32 Stukas as estimates or drop them.
5. **5-02 comment**: "over 12,000 rounds" should be 4,000 shells from 250
   guns.
6. **4-01 briefing**: "north of Prokhorovka" does not fit 8 July.
7. **4-00/4-01 notes**: the PTAB date and the rounds per BK 3.7 are
   disputed. They can stay, but are not certain. (The BK 3.7 now has
   12 rounds per gun, as migflug gives.)
8. **5-01 comment**: "28 June one of the heaviest days" and the fuel
   trucks are unsourced. Keep them as game premises.

## Sources

1. [Detachment Kuhlmey](https://en.wikipedia.org/wiki/Detachment_Kuhlmey), Wikipedia
2. [Battle of Vuosalmi](https://en.wikipedia.org/wiki/Battle_of_Vuosalmi), Wikipedia
3. [Battle of Tali–Ihantala](https://en.wikipedia.org/wiki/Battle_of_Tali%E2%80%93Ihantala), Wikipedia
4. [Vyborg–Petrozavodsk offensive](https://en.wikipedia.org/wiki/Vyborg%E2%80%93Petrozavodsk_offensive), Wikipedia
5. [Battle of Moscow](https://en.wikipedia.org/wiki/Battle_of_Moscow), Wikipedia
6. [Konev's Golgotha: Operation Typhoon strikes the Soviet Western Front](https://www.helion.co.uk/military-history-books/konevs-golgotha-operation-typhoon-strikes-the-soviet-western-front-october-1941.php), Helion
7. [10 cities the Red Army liberated already in 1941](https://www.gw2ru.com/history/234953-10-cities-that-the-red-army-liberated-already-in-1941), and ["Russians recapture Klin"](https://paperspast.natlib.govt.nz/newspapers/WC19411217.2.66), 17 December 1941 newspaper
8. [Stalingrad Tractor Factory](https://www.tracesofwar.com/sights/10577/Traktorfabriek-Volgograd.htm), TracesOfWar; [Flames of War article](https://www.flamesofwar.com/hobby.aspx?art_id=999)
9. [Grossdeutschland Panzer Grenadier Division – 5 July 1943](https://warhistory.org/article/grossdeutschland-panzer-grenadier-division-5-july-1943?amp=0); [Tank Archives on Cherkasskoye](https://www.tankarchives.com/2016/08/world-of-tanks-history-section-battle.html); [67th Guards Rifle Division](https://en.wikipedia.org/wiki/67th_Guards_Rifle_Division)
10. [Battle of Prokhorovka](https://en.wikipedia.org/wiki/Battle_of_Prokhorovka), Wikipedia; [Dupuy Institute: losses of the 31st and 32nd Tank Brigades](https://dupuyinstitute.org/2019/09/17/losses-of-the-32nd-and-31st-tank-brigades-at-prokhorovka/)
11. [Ju 87 G variants](https://www.nevingtonwarmuseum.com/ju-87-g.html), Nevington War Museum; [Ju 87G-1](https://old-wiki.warthunder.com/Ju_87G-1), War Thunder wiki (a game wiki: weak)
12. [Junkers Ju 87](https://en.wikipedia.org/wiki/Junkers_Ju_87), Wikipedia
13. [Kursk air battle 1943: Il-2s, Stukas and the fight above the tanks](https://migflug.com/afterburner/kursk-air-battle-1943-il-2-ptab-ju-87g-hs-129/), migflug; [PTAB (bomb)](https://en.wikipedia.org/wiki/PTAB_(bomb)), Wikipedia
14. [Russian OOB during 1944 offensive on Karelian Isthmus](https://forum.axishistory.com/viewtopic.php?p=1786550), Axis History Forum
15. [3 July 1944](https://ww2db.com/event/today/7/3/1944), WW2DB; [Hellish history: the 1944 Russian war against Finland](https://nationalinterest.org/node/66822), National Interest
16. [Lavochkin La-7](https://en.wikipedia.org/wiki/Lavochkin_La-7), Wikipedia
17. [Yakovlev Yak-3](https://en.wikipedia.org/wiki/Yakovlev_Yak-3), Wikipedia
18. [A beginner's guide to the Soviet air force over Courland](https://airwarpublications.com/a-beginners-guide-to-the-soviet-air-force-over-courland/), Air War Publications
