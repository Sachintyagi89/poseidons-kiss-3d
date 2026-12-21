# Poseidon's Kiss, Part III: the third dimension

A 3D re-run of [noclipepe/poseidons-kiss](https://github.com/noclipepe/poseidons-kiss).

That study used GPT-6.3 Astra to design a toilet bowl that splashes less. Its model is 2D. Its README lists "no 3D" as limitation 1 and invites peer review. This is a review.

Claude Fable 5.2 wrote the solver, the experiments, the renderer and the film in this repo. The 3D solver uses no code from the original repo. One file, `astra2d_port.cpp`, is a port of the original 2D solver, made to compare the two models. Two bowl shapes and the list of test drops also come from the original repo, so the comparison is fair.

**These are model estimates. No physical toilets were tested.**

## Three results

### 1. In 3D, the winning bowl does not beat the standard bowl

The original study reports 53% fewer high splashes for its design, Custom #18, against the best standard bowl, the Wide basin (8 against 17 in 120 paired drops, p = 0.093).

I ran the same drops in 3D. Both bowls get the same drop each time.

| Grid | Paired drops | Wide basin reached the line | Custom #18 reached the line | Custom #18 was lower | Test |
|---|---|---|---|---|---|
| 6 mm (the original grid) | 60 | 5 | 5 | 34 of 60 | sign test p = 0.37 |
| 4.5 mm | 30 | 16 | 14 | 18 of 30 | sign test p = 0.36, McNemar p = 0.5 |

The mean gap is 1.2 mm on the 6 mm grid and 4.1 mm on the 4.5 mm grid, in favour of Custom #18. Neither gap is distinguishable from chance. A larger sample can still find a small effect.

### 2. The splash height depends on the grid

The same 12 drops, the same bowl, three cell sizes.

| Cell size | Median splash above the water | Drops that reached the line |
|---|---|---|
| 6 mm | 32 mm | 1 of 12 |
| 4.5 mm | 114 mm | 6 of 12 |
| 3.75 mm | 186 mm | 9 of 12 |

One centred drop on four grids gives 18, 132, 287 and 324 mm (`data/single_drop_grid.csv`).

The cause is known. A sphere that enters deep water leaves a cavity. The cavity closes and throws up a thin jet. A model without surface tension has nothing that limits how thin that jet gets, so a finer grid makes a thinner and faster jet. The original model has no surface tension and publishes no grid test. A splash count from one grid, in this class of model, is a property of the grid.

### 3. The water depth is the big lever

The same 12 drops in the Wide basin. Only the water level changes. The seat line stays 197 mm above the floor.

| Water depth | 4.5 mm grid: median reach from the floor | Reached the line | 3.75 mm grid: median reach from the floor | Reached the line |
|---|---|---|---|---|
| 100 mm (standard) | 214 mm | 6 of 12 | 286 mm | 9 of 12 |
| 70 mm | 104 mm | 0 of 12 | 112 mm | 0 of 12 |
| 40 mm | 55 mm | 0 of 12 | 58 mm | 0 of 12 |
| 20 mm | 38 mm | 0 of 12 | 42 mm | 0 of 12 |

With 30 mm less water, the sphere reaches the floor before a deep cavity forms. No deep cavity means no tall jet. This result holds on both grids, which the bowl result and the height numbers do not.

Read this result with care. It says that shallow water removes the tall central jet. It does not say that shallow water is clean. See limits 8, 9 and 10.
The first film, `poseidon-3d.mp4`, ends on "The fix is 3 cm less water". That line is too strong. The research below does not support it.

## The same drop in 2D and in 3D

`2d-vs-3d.mp4` and `2d-vs-3d.png` show one drop in two models. Both use this solver, the wide bowl, the 4.5 mm grid, a 48 mm object and 100 mm of water.
The 2D model is this solver in flat mode (`POS_SLAB=1`): a slab 8 cells thick, a flat bowl profile and a log in place of the sphere. It is not the code of the 2D study.

| | 2D model | 3D model |
|---|---|---|
| Widest hole in the water, 10 mm below the surface | 76 mm | 59 mm |
| Most water more than 20 mm above the surface | 3.5% of the bowl | 0.1% of the bowl |
| Highest rise of the surface near the wall | 33 mm | under 1 mm |
| Top of the jet | 139 mm | 132 mm |

In 2D the water can only move left or right, so the surface heaves and waves run to the walls. In 3D the water spreads in a ring, and the surface stays almost flat.
The jet top is about the same. The 2D jet is a sheet as long as the log. The 3D jet is a thread.
In this run the 2D log slows faster than the 3D ball: 1.09 against 1.40 m/s after 50 ms. The 2D study moves its object on a fixed path, so its splash is larger than this 2D run.

To build the files again:

    POS_DRIFT=0.15 POS_DRIFT_T=1.5 POS_TOP=640 POS_SLAB=1 ./solve3d <wide bowl> 0 0 24 1.06 4.5 0.7 1 video/dumps/cmp2d.bin 0.0035
    POS_DRIFT=0.15 POS_DRIFT_T=1.5 POS_TOP=640 ./solve3d <wide bowl> 0 0 24 1.06 4.5 0.7 1 video/dumps/cmp3d.bin 0.0035
    python3 compare2d3d.py
    ./render video/dumps/cmp2d.bin 584 600 1.35 0 1 - 1 | ffmpeg ... video/clips/cflat/f_%04d.jpg
    ./render video/dumps/cmp3d.bin 584 600 1.35 0 1 - 2 | ffmpeg ... video/clips/cslice/f_%04d.jpg
    ./render video/dumps/cmp3d.bin 584 600 1.35 14 1 - 0 | ffmpeg ... video/clips/cfull/f_%04d.jpg
    cd video && node capture.mjs compare.html 231 frames_cmp

## The 2D study's solver next to the 3D solver

`astra-vs-fable.mp4` (30 s) shows one drop in both models: Custom #18 (the bowl the 2D study recommends), a 48 mm object, a 230 mm fall.
The first half is a side view. The second half is a top view. A 2D model has no depth, so its top view shows the same slice in every row.
In this drop the highest marker of the 2D model is at 67 mm when the study's run stops, and at 137 mm with 1.05 s. The 3D model gives 185 mm.
Build it with `video/build_views.py`, `render` (modes 1, 3, 4 and 5) and `video/views.html`. The table below is from the same drop in the wide bowl (`video/astra.html`).
The left side is `astra2d_port.cpp`. It is a port of the 2D study's `solve.cpp`: the same method, constants and order of steps. The study's own file is not run.
`python3 check_port.py <the study's runs.csv>` checks the port. For Custom #18, 26 of 120 drops match the archive to the last digit. The medians are 76.6 and 78.6 mm (archive: 78.7 and 75.1 mm).
The study's repository has no licence. Ask its author before you publish the port.

What differs in this drop:

| | 2D study | 3D |
|---|---|---|
| Object under water | fixed path, gains speed to 2.4 m/s, then stops in 32 mm | slows to 1.3 m/s at the floor |
| Highest water rise near the wall | 30 mm | under 1 mm |
| Most water more than 20 mm above the surface | 12% of the bowl | 0.1% of the bowl |
| Hole in the water | 76 mm wide, open for about 230 ms | 59 mm wide, closed at about 110 ms |
| Highest water at 0.51 s after release | 129 mm, still rising | 148 mm, at its top |

The 2D run stops 0.51 s after release (340 steps). That is 0.29 s after the object reaches the water.
`python3 port_runtime.py` runs the port for 340 and for 700 steps on the 120 validation drops (`data/port_runtime.csv`):

| | 340 steps (0.51 s) | 700 steps (1.05 s) |
|---|---|---|
| Median peak, wide bowl | 78.5 mm | 138.3 mm |
| Median peak, Custom #18 | 77.5 mm | 143.4 mm |
| High splashes, wide bowl | 16 of 120 | 83 of 120 |
| High splashes, Custom #18 | 6 of 120 | 93 of 120 |
| McNemar p for the high splashes | 0.031 | 0.076 |

In 80 of 120 drops the peak of the short run falls in its last 10 steps. In 105 of 120 drops the water goes more than 5 mm higher after the short run stops.
So the short run measures how far the splash is at 0.51 s. It does not measure how high the splash goes.
The counts change by one or two when the drop inputs are rounded. This table uses `data/drops.csv` (4 decimals).

To build the film: run `astra2d_port` with a dump file and 700 steps, run `solve3d` with a frame each 1.5 ms for 0.3 s, then `compare_astra.py`, `render` (modes 1 and 3) and `video/astra.html` with `capture.mjs`.

## Terms

- **Splash height (h8):** the highest level that 0.2 ml of water reaches at one moment. One stray marker does not count.
- **The line:** 197 mm above the bowl floor. That is 97 mm above the standard 100 mm of water, the same threshold as the original study.
- **Reached the line:** 0.2 ml of water at or above the line at one moment.

## The model

- 3D FLIP/PIC fluid on a staggered grid. FLIP share 0.95. 8 markers per cell, up to 1.2 million markers per drop.
- The sphere has mass (density 1.06 g/ml, the low end of measured stool density: Penn et al. 2018, Water Research 132). The pressure solve includes the sphere, so the water slows it down. The original model moves the sphere on a set path.
- Pressure solve: conjugate gradient with a MIC(0) preconditioner, relative residual 1e-4.
- The bowl is the original 2D wall profile turned into a 3D shape. Each height has an ellipse. The left and right walls set the x axis. Their mean sets the y axis.
- Fall height 230 mm, impact speed 2.1 m/s, 0.7 s of simulated time. The original study stops at 0.51 s.
- Water that leaves over the rim is counted and removed.

## Checks

- **Dam break:** the solver matches the Martin and Moyce (1952) experiment. For the tall column the mean error is under 1% and the worst point is 5%. For the square column the mean error is 5 to 6% and the worst point is 12%. Run `python3 validate_dam.py`.
- **Still water:** flat water stays flat. The highest marker rises 0.2 mm on the 3.75 mm grid.
- **Seeds:** a second seed changes one test drop from 17.8 to 18.2 mm.
- **Mirror:** a drop 15 mm left and the same drop 15 mm right give 53 and 34 mm. One drop is chaotic. Read the tables, not one run.

## Limits

1. Result 2 applies to this solver too. No splash height here is grid-converged. The comparisons use the same grid on both sides.
2. No surface tension and no air. Real jets break into drops, and a real splash depends on how the surface wets.
3. The 3D bowl shape is my assumption. The original study defines a 2D profile only.
4. The object is a rigid sphere.
5. The sample is 60 pairs on one grid and 30 on the other, from the first 60 of the 120 original drops. The depth and grid tests use 12 drops.
6. A small term moves markers apart when a cell holds more than 1.5 times the normal count (`POS_DRIFT=0.15`). The batches use it. The still-water check passes with it.
7. In the 70 mm runs on the 3.75 mm grid, a single marker (0.007 ml) crossed the line in one drop of 12. That is below the 0.2 ml threshold.
8. The model does not show the sideways spray of a shallow impact. A real object that hits shallow water squeezes a thin, fast sheet of water out to the sides. In the 20 mm run, the model puts 0.0 ml of airborne water more than 60 mm from the centre, and the fastest airborne water moves at 0.4 m/s after a 2.1 m/s impact. That sheet is thinner than one cell, so the grid cannot hold it. The shallow-water result covers the central jet only.
9. The sphere is rigid, so it cannot deform or break. It does reach the floor faster in shallow water: about 1.2 m/s in 100 mm of water, 1.4 m/s in 70 mm, 1.6 m/s in 40 mm and 1.9 m/s in 20 mm. A soft object at those speeds can spatter. The model cannot show that.
10. Both models assume that an air pocket opens behind the object on every drop. The tall jet comes from that air pocket. Lab work shows that a smooth object that water wets makes no air pocket below about 7 m/s, and a toilet drop is about 2 m/s. A water-repellent or rough object makes one at 2 m/s. No one has measured which kind a stool is. Neither model has surface tension or air, so neither can decide it. See Research.

## Research

What the lab work says, and where it comes from. All of it uses balls in tanks. No published study drops a stool into a real toilet.

- **The tall jet needs an air pocket.** The pocket closes and fires a thin jet. A golf ball at 2 m/s gave a jet of about 20 m/s. Gekle and Gordillo, University of Twente and Universidad de Sevilla, J. Fluid Mech. 663 (2010): https://arxiv.org/abs/0907.5154
- **The surface decides the air pocket.** A ball that water wets makes none below about 7 m/s. A water-repellent ball makes one. Duez, Ybert, Clanet and Bocquet, Universite Lyon 1, Nature Physics 3 (2007): https://arxiv.org/abs/cond-mat/0701093
- **A water-repellent ball makes an air pocket from a drop of about 2 cm.** Aristoff and Bush, MIT, J. Fluid Mech. 619 (2009); Aristoff, Truscott, Techet and Bush, Physics of Fluids 22 (2010): https://thales.mit.edu/bush/wp-content/uploads/2012/09/Aristoff-PoF.pdf
- **Toilet paper.** One sheet on the water made the jet taller. Three or four sheets that the ball did not pierce stopped the splash. Watson, Stephen and Dickerson, University of Central Florida, Physics of Fluids 30 (2018); Watson, Souchik, Weinberg, Bom and Dickerson, J. Fluids and Structures 94 (2020): https://par.nsf.gov/servlets/purl/10204032
- **A water-repellent patch or roughness also triggers the air pocket at low speed.** Watson, Bom, Weinberg, Souchik and Dickerson, University of Central Florida, Phys. Rev. Fluids 6 (2021): https://par.nsf.gov/servlets/purl/10223061 and Zhao, Chen and Wang, Scientific Reports 4 (2014): https://pmc.ncbi.nlm.nih.gov/articles/PMC4064338
- **A 2D model piles up more water than a 3D model.** Hulin and co-authors, J. Fluid Mech. 944 (2022), "Gravity effects in two-dimensional and axisymmetric water impact models".
- **Stool properties** (width, density, firmness). Penn and co-authors, Eawag, the Swiss Federal Institute of Aquatic Science and Technology, Faecal Sludge Methods Book, chapter 7: https://www.eawag.ch/fileadmin/Domain1/Abteilungen/sandec/publikationen/EWM/FS_Methods_Book/Ch07.pdf and de Loubens and co-authors, Techniques in Coloproctology (2020): https://link.springer.com/article/10.1007/s10151-020-02174-0
- **The flush is the larger hygiene risk.** A lidless commercial flush threw an aerosol plume about 1.5 m in 8 seconds. Crimaldi and co-authors, University of Colorado Boulder, Scientific Reports 12 (2022): https://www.nature.com/articles/s41598-022-24686-5

## Run it

```bash
clang++ -O3 -std=c++17 -o solve3d solve3d.cpp
clang++ -O3 -std=c++17 -o render render.cpp
python3 experiments.py bowls6      # also: bowls45, grid, depth, depthfine
python3 analyze.py                 # prints the tables of this README
python3 validate_dam.py
./video/make_clips.sh              # needs ffmpeg
./video/make_film.sh               # needs node and Google Chrome
```

All batches together take about 2 hours on a 10-core laptop. Finished runs are kept in `data/*.csv`, and an interrupted batch resumes.

## Files

| File | Content |
|---|---|
| `solve3d.cpp` | the 3D solver |
| `render.cpp` | the cut-away renderer |
| `experiments.py`, `runner.py` | the batches |
| `analyze.py` | the statistics, written to `data/summary.json` |
| `validate_dam.py` | the dam-break check |
| `data/` | every run, one row per drop |
| `video/` | the film page and its build scripts |

## Credit

The problem, the bowl shapes, the test drops and the name are from [@noclipepe](https://x.com/noclipepe) and GPT-6.3 Astra. Peer review of this review is open.
