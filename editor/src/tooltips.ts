/* Generated verbatim from WideSky Assignment Picker — 60 exact long explanations. */
export const CTRL_TOOLTIPS: string[][] = [
  [
    "Room / Early level\nRange: 0-100 percent\nDefault: 60\n- Sets loudness of the first wall reflections, the earliest echoes that tell the ear how close the walls are.\n- Low: first reflections fade, sound feels more distant and wash-led.\n- High: first reflections stand out, sound feels closer, smaller and more present.",
    "Room / Room size\nRange: 0-100 percent\nDefault: 50\n- Sets spacing of reflections and wash lengths inside the room model; decay time stays a separate control.\n- Low: reflections pack tightly, room feels small and intimate.\n- High: reflections spread wider, room feels larger while decay setting stays unchanged.",
    "Room / Early spread\nRange: 15-60 milliseconds\nDefault: 30\n- Sets the time window holding the early reflections.\n- Low: reflections arrive packed together, front of the sound feels tight and focused.\n- High: reflections spread across a wider window, front feels larger and softer.",
    "Room / Diffusion amount\nRange: 0-100 percent\nDefault: 50\n- Sets smearing of the wash, how much separate echoes melt into one smooth body.\n- Low: separate echoes stay audible, texture feels grainy and distinct.\n- High: echoes melt into smooth wash, texture feels even and cloud-like.",
    "Room / Wall damping\nRange: 0-100 percent\nDefault: 50\n- Sets brightness of early reflections only, as if changing wall material.\n- Low: early reflections stay bright, like hard bare walls.\n- High: early reflections turn soft and dark, like furnished or padded walls."
  ],
  [
    "Hall / Early level\nRange: 0-100 percent\nDefault: 40\n- Sets loudness of the first wall reflections in the hall.\n- Low: first reflections fade, hall feels distant and wash-led.\n- High: first reflections stand out, hall feels closer and more defined at the front.",
    "Hall / Hall size\nRange: 0-100 percent\nDefault: 60\n- Sets spacing of reflections and wash lengths inside the hall model; decay time stays separate.\n- Low: reflections pack tighter, hall feels smaller.\n- High: reflections spread wider, hall feels larger and more spacious.",
    "Hall / Early spread\nRange: 30-120 milliseconds\nDefault: 85\n- Sets the time window holding early reflections, wider than Room because hall walls sit farther away.\n- Low: early reflections arrive sooner and tighter, front feels firmer.\n- High: early reflections spread later and wider, front feels larger and softer.",
    "Hall / Diffusion amount\nRange: 0-100 percent\nDefault: 60\n- Sets smearing of the hall wash.\n- Low: separate echoes stay audible inside the tail.\n- High: tail melts into one smooth, even wash.",
    "Hall / Wall damping\nRange: 0-100 percent\nDefault: 50\n- Sets brightness of early reflections only.\n- Low: early reflections stay bright and hard-walled.\n- High: early reflections turn soft and dark, like absorbent hall surfaces."
  ],
  [
    "Plate / Plate size\nRange: 0-100 percent\nDefault: 50\n- Sets spacing of tank delays inside the plate model.\n- Low: tank delays pack tighter, plate feels smaller and quicker.\n- High: tank delays spread wider, plate feels larger and slower to settle.",
    "Plate / Diffusion amount\nRange: 0-100 percent\nDefault: 70\n- Sets smearing of the plate wash.\n- Low: grain stays audible in the tail.\n- High: tail melts smooth and even, classic plate sheen.",
    "Plate / Input bandwidth\nRange: 0-100 percent\nDefault: 60\n- Sets brightness of sound entering the plate tank.\n- Low: input turns mellow, tail starts dark and soft.\n- High: input stays crisp, tail starts bright with clear attack detail.",
    "Plate / Tank damping\nRange: 0-100 percent\nDefault: 50\n- Sets darkness growth inside the plate tank as the tail rings.\n- Low: tail keeps brightness longer.\n- High: tail darkens faster as it decays.",
    "Plate / Modulation depth trim\nRange: 0-100 percent\nDefault: 50\n- Scales how deep the plate modulation moves; overall modulation amount stays a separate core control.\n- Low: movement stills, tail feels static and steady.\n- High: movement deepens, tail shimmers and swirls more."
  ],
  [
    "Spring / Drip amount\nRange: 0-200 percent\nDefault: 100\n- Sets spring chirp strength on attack, the splashy ping when a note hits the spring.\n- Low: chirp fades, spring sounds smoother and less splashy.\n- High: chirp doubles past the reference level, classic exaggerated splash.",
    "Spring / Spring tension\nRange: 0-100 percent\nDefault: 50\n- Sets tightness of spring response.\n- Low: response feels loose, darker and slower.\n- High: response feels tight, brighter and quicker.",
    "Spring / Spring length\nRange: 0-100 percent\nDefault: 50\n- Sets delay spacing inside the spring model.\n- Low: spacing shortens, spring feels compact and tighter.\n- High: spacing lengthens, spring feels looser and darker.",
    "Spring / Input drive\nRange: 0-100 percent\nDefault: 50\n- Sets level pushing into the spring model.\n- Low: spring stays clean and gentle.\n- High: drive adds grit and extra splash on loud notes.",
    "Spring / Flutter amount\nRange: 0-100 percent\nDefault: 40\n- Sets wobble inside the spring tail.\n- Low: tail stays steady and stable.\n- High: tail wobbles more, unstable and vintage in character."
  ],
  [
    "Swell / Swell time\nRange: 50-2000 milliseconds\nDefault: 400\n- Sets time for wet sound to rise after a note starts.\n- Low: wet sound rises fast, close to normal reverb attack.\n- High: wet sound rises slowly, notes bloom in ambient style with soft front.",
    "Swell / Swell sensitivity\nRange: 0-100 percent\nDefault: 50\n- Sets how easily playing level triggers the swell rise.\n- Low: only loud playing triggers a clear swell.\n- High: gentle playing still triggers the swell rise.",
    "Swell / Attack shape\nRange: 0-100 percent\nDefault: 50\n- Sets curve of the swell rise.\n- Low: rise starts gently and gathers late.\n- High: rise starts firmly and reaches level sooner within the swell time.",
    "Swell / Diffusion amount\nRange: 0-100 percent\nDefault: 70\n- Sets smearing of the swell wash.\n- Low: separate echoes stay audible behind the swell.\n- High: wash melts smooth, swell feels like one rising body.",
    "Swell / Early level\nRange: 0-100 percent\nDefault: 30\n- Sets loudness of first reflections under the swell.\n- Low: front stays empty, swell dominates.\n- High: first reflections add presence and closeness at the front."
  ],
  [
    "Bloom / Bloom time\nRange: 100-3000 milliseconds\nDefault: 600\n- Sets time for wet sound to rise and open after a note.\n- Low: bloom opens faster, closer to normal attack.\n- High: bloom opens slowly, long ambient rise.",
    "Bloom / Diffusion amount\nRange: 0-100 percent\nDefault: 80\n- Sets smearing of the bloom wash.\n- Low: separate echoes stay audible.\n- High: wash melts into one smooth body.",
    "Bloom / Bloom level\nRange: 0-100 percent\nDefault: 60\n- Sets thickness and loudness of the wash body once bloomed.\n- Low: body stays thin and behind the dry sound.\n- High: body thickens and surrounds the dry sound.",
    "Bloom / Early level\nRange: 0-100 percent\nDefault: 20\n- Sets loudness of first reflections.\n- Low: front stays empty, bloom dominates.\n- High: first reflections add closeness and definition.",
    "Bloom / Modulation trim\nRange: 0-100 percent\nDefault: 50\n- Scales modulation depth inside the bloom.\n- Low: movement stills, wash feels static.\n- High: movement deepens, wash shimmers more."
  ],
  [
    "Cloud / Swell time\nRange: 100-3000 milliseconds\nDefault: 800\n- Sets time for the cloud wash to rise after a note.\n- Low: cloud rises faster, more present at the front.\n- High: cloud rises very slowly, deep ambient wash with almost no attack.",
    "Cloud / Diffusion amount\nRange: 0-100 percent\nDefault: 90\n- Sets smearing of the cloud wash.\n- Low: separate echoes stay audible inside the cloud.\n- High: wash melts fully smooth, no separate echoes.",
    "Cloud / Cloud density\nRange: 0-100 percent\nDefault: 70\n- Sets thickness of the wash body.\n- Low: cloud stays thin and transparent.\n- High: cloud thickens into a dense surrounding body.",
    "Cloud / Early level\nRange: 0-100 percent\nDefault: 10\n- Sets loudness of first reflections.\n- Low: almost no front reflections, pure wash.\n- High: first reflections add closeness against the wash.",
    "Cloud / Modulation trim\nRange: 0-100 percent\nDefault: 50\n- Scales modulation depth inside the cloud.\n- Low: movement stills.\n- High: movement deepens, cloud slowly swirls."
  ],
  [
    "Chorale / Vowel amount\nRange: 0-100 percent\nDefault: 60\n- Sets strength of vowel colouring in the tail, like a choir shaping the wash.\n- Low: vowel colour fades, tail sounds like plain dark reverb.\n- High: vowel colour strengthens, tail sounds vocal and choir-like.",
    "Chorale / Resonance\nRange: 0-100 percent\nDefault: 50\n- Sets sharpness of the vowel peaks.\n- Low: peaks stay broad and soft.\n- High: peaks sharpen, sound turns more vocal and focused.",
    "Chorale / Vowel shape\nRange: 0-100 percent\nDefault: 50\n- Sets which vowel colour dominates the tail, moving through vowel positions across the range.\n- Low: darker, rounder vowel colour.\n- High: brighter, more open vowel colour.",
    "Chorale / Formant rate\nRange: 0-100 percent\nDefault: 40\n- Sets speed of vowel movement through the tail.\n- Low: vowel colour drifts slowly.\n- High: vowel colour moves fast and warbles.",
    "Chorale / Diffusion amount\nRange: 0-100 percent\nDefault: 70\n- Sets smearing of the chorale wash.\n- Low: separate echoes stay audible.\n- High: wash melts smooth behind the vowel colour."
  ],
  [
    "Shimmer / Pitch step\nRange: -12, -7, -5, -3, 0, +3, +5, +7, +12 semitones\nDefault: +12\n- Sets musical interval of the pitch-shifted layer inside the tail; steps only, no in-between values.\n- Low steps shift down, tail darkens and deepens; zero adds no pitch change.\n- High steps shift up, +12 gives the classic octave-up shimmer.",
    "Shimmer / Shimmer amount\nRange: 0-100 percent\nDefault: 50\n- Sets loudness of the pitch-shifted layer.\n- Low: shifted layer hides behind plain wash.\n- High: shifted layer stands out clearly above the wash.",
    "Shimmer / Pitch feedback\nRange: 0-100 percent\nDefault: 50\n- Sets how much shifted layer recirculates and shifts again, compounding interval stacking.\n- Low: one gentle shifted layer.\n- High: layer compounds, stacking intervals into a rising halo.",
    "Shimmer / Diffusion amount\nRange: 0-100 percent\nDefault: 70\n- Sets smearing of the wash under the shimmer layer.\n- Low: separate echoes stay audible.\n- High: wash melts smooth, shimmer floats on even body.",
    "Shimmer / Brightness trim\nRange: 0-100 percent\nDefault: 50\n- Sets high frequency level of the shimmer layer.\n- Low: shimmer layer turns soft and dark.\n- High: shimmer layer turns bright and sparkling."
  ],
  [
    "Magneto / Head spacing\nRange: 0-100 percent\nDefault: 50\n- Sets time gap between echo heads, like spacing of tape playback heads.\n- Low: heads sit close, repeats bunch tightly.\n- High: heads spread apart, repeats step out with wider gaps.",
    "Magneto / Feedback amount\nRange: 0-100 percent\nDefault: 50\n- Sets repeats strength, how much echo feeds back for more repeats.\n- Low: few repeats, tail ends sooner.\n- High: many repeats, tail builds and sustains.",
    "Magneto / Head count\nRange: 2-4\nDefault: 3\n- Sets number of echo heads, whole numbers only.\n- Two heads: simpler, sparser repeat pattern.\n- Four heads: denser, more complex repeat pattern.",
    "Magneto / Tape saturation\nRange: 0-100 percent\nDefault: 40\n- Sets soft grit added on repeats, like tape pushed hard.\n- Low: repeats stay clean.\n- High: repeats gain grit and compression character.",
    "Magneto / Wow amount\nRange: 0-100 percent\nDefault: 40\n- Sets slow pitch wobble on repeats, like uneven tape speed.\n- Low: repeats stay steady in pitch.\n- High: repeats wobble more, worn-tape character."
  ],
  [
    "Nonlinear / Shape\nRange: Gated, reverse, swell\nDefault: Gated\n- Sets envelope kind shaping the tail; three named shapes only.\n- Gated: tail rings then cuts off at shape time.\n- Reverse: tail rises backwards into the note. Swell: tail rises then falls in a shaped arc.",
    "Nonlinear / Shape time\nRange: 50-2000 milliseconds\nDefault: 400\n- Sets length of the nonlinear envelope.\n- Low: envelope is short, effect feels tight and percussive.\n- High: envelope stretches long, effect feels broad and dramatic.",
    "Nonlinear / Diffusion amount\nRange: 0-100 percent\nDefault: 60\n- Sets smearing of the wash inside the envelope.\n- Low: separate echoes stay audible.\n- High: wash melts smooth inside the shaped envelope.",
    "Nonlinear / Early level\nRange: 0-100 percent\nDefault: 40\n- Sets loudness of first reflections.\n- Low: front stays empty, envelope dominates.\n- High: first reflections add closeness and attack definition.",
    "Nonlinear / Gate threshold\nRange: 0-100 percent\nDefault: 50\n- Sets level where gated shape cuts the tail.\n- Low: gate holds longer, tail rings further before cut.\n- High: gate cuts sooner, tighter and more abrupt ending."
  ],
  [
    "Reflections / Reflection level\nRange: 0-100 percent\nDefault: 80\n- Sets loudness of discrete reflections, the separate wall echoes that define this type.\n- Low: reflections fade, sound turns plain and dry-led.\n- High: reflections stand out strongly, clear wall-echo character.",
    "Reflections / Wall distance\nRange: 0-100 percent\nDefault: 50\n- Sets delay before reflections arrive, as if moving walls farther away.\n- Low: reflections arrive soon, space feels small and close.\n- High: reflections arrive later, space feels larger.",
    "Reflections / Reflection spread\nRange: 0-100 percent\nDefault: 50\n- Sets time window holding the reflections.\n- Low: reflections pack tightly, tight slap character.\n- High: reflections spread wider, softer and larger front.",
    "Reflections / Wall damping\nRange: 0-100 percent\nDefault: 50\n- Sets brightness of reflections.\n- Low: reflections stay bright, hard walls.\n- High: reflections turn soft and dark, absorbent walls.",
    "Reflections / Diffusion amount\nRange: 0-100 percent\nDefault: 30\n- Sets smearing of reflections.\n- Low: discrete echoes stay separate and clear.\n- High: echoes melt toward smooth wash, losing discrete character."
  ]
]
