
> **About this fork**
>
> This is a Qt 6 port of [BGI-flexlab/SOAPTyping](https://github.com/BGI-flexlab/SOAPTyping), maintained
> separately from upstream. The analysis logic is unchanged; what differs is the toolchain, where the
> program keeps its data, and a few naming/UI conveniences. See [Differences from upstream](#differences-from-upstream).
>
> **The HLA database is not in this repository.** `SoapTypingDB.db` is ~100 MB and is replaced wholesale on
> every IMGT/HLA release, so it is excluded via `.gitignore`. A fresh clone will build but will not run
> until you supply it — see [Getting the database](#getting-the-database).

## Intruduction
SOAPTyping is a novel HLA genotyping tool capable of producing accurate predictions from Sanger sequencing data files of both HLA classes I and II (Table1) by comparison to the IMGT/HLA database.

>**Table 1** HLA molecules and the respective exon regions that can be analyzed by SOAPTyping

| Locus | exon|
| :--- | :--- |
| HLA-A	| 1,2,3,4,5,6 |
| HLA-B	| 1,2,3,4,5 |
| HLA-C	| 1,2,3,4,5,6,7 |
| HLA-DRB1	| 1,2,3,4 |
| HLA-DRB3,4,5	| 2,3 |
| HLA-DQA1	| 1,2,3,4 |
| HLA-DQB1	| 1,2,3,4 |
| HLA-DPB1	| 1,2,3,4 |
| HLA-G	| 2,3,4 |
| HLA-DPA1	| 1,2,3,4 |

The Figure 1 is a snapshot of SOAPtyping. There are 6 function area:Toolbar, Base Navigator, Sequence display, Sample list display, Allele match list display and Electropherogram. Detail descriptions of each function area can be found at the Section 1.1 of the SOAPTyping supplementary material file in the doc directory of github website.

>**Figure 1** The SoapTyping application main window.
![mainUI][1]

The outline of the HLA typing workflow using SOAPTyping can be described as follow.

 1. Sequences derived from the input files are aligned to the consensus sequence and alleles sequence in the database in order to select the eligible allele pairs.
 2. Then, the candidate allele pairs are sorted according the mismatches they contain and displayed in the allele match list (Fig 1).
 3. Finaly users should choose a suitable allele pair and edit the mismatched positions (if needed) until all the mismatch sites are eliminated to get the ultimate result.

User can follow the steps in the "Propositional Workflow" to perform the analysis.

------

## Installation

### Use the pre-compiled executables
The [upstream releases](https://github.com/BGI-flexlab/SOAPTyping/releases) are Qt 5 builds of the original
project and do **not** correspond to this fork. This fork publishes no binaries; build it from source.

### Getting the database

The program needs `SoapTypingDB.db`, which this repository does not carry. Obtain it in one of two ways:

- **Copy an existing one.** Take `SoapTypingDB.db` from a working installation and place it at
  `dependence/DataBase/SoapTypingDB.db` before packaging. On first run the program copies it into the
  user data directory (below) as its working copy.
- **Build it from IMGT/HLA.** Launch the program and use *Update Database* — see
  [Database update](#database-update). This is also how you refresh the reference data later; you do not
  need a new build to update alleles.

### Compile from source

#### Prerequisites

**Qt 6.9 or newer** (developed against 6.11.1) plus a C++17 compiler. The `.pro` enforces the minimum and
will stop with a clear error on older Qt, because a Qt 5 build would silently compile to different
behaviour (`QMultiMap::insert`, `QStringView` semantics) and `QCheckBox::checkStateChanged` only exists
from 6.9. `QT_DISABLE_DEPRECATED_BEFORE=0x060000` is set to keep Qt 5 idioms from creeping back in.

On macOS, Homebrew's `qt` formula is what the packaging script looks for:

```
brew install qt
```

#### macOS — build and package

`package_mac.sh` does everything: out-of-source build, `macdeployqt` (Qt frameworks, the `sqldrivers`
and `platforms` plugins, and the SVG image-format plugin the toolbar icons need), copying the read-only
data into the bundle, then ad-hoc signing and verifying.

```
./package_mac.sh              # incremental
./package_mac.sh --clean      # wipe build/ first
QMAKE=/path/to/qmake ./package_mac.sh
```

The result is `SoapTyping.app` in the project root — double-clickable, no terminal. It is ad-hoc signed,
so the first launch on another machine needs right-click → Open.

To build without packaging:

```
mkdir -p build && cd build
qmake ../src/HLA.pro && make -j$(sysctl -n hw.ncpu)
```

Build out of source. The old in-source recipe (`cd src && qmake && make && cp ./soaptyping ../dependence`)
left generated files scattered through `src/`.

#### Windows and Linux

The source is written to be portable (no POSIX-only headers, `thread_local` rather than `__thread`,
`QDir::separator()` rather than hard-coded slashes) and the `.pro` still carries the `win32` resource
rule, but **neither platform is currently built or tested here, and there is no packaging script for
them.** Expect to work out `windeployqt`/`linuxdeployqt` yourself. MSVC will warn (C4996) about the CRT
functions the original code uses.

----

## Propositional Workflow

The propositional workflow is demonstrated in Figure 2.
>**Figure 2** The propositional workflow of SOAPTyping
![propositionalWorkflow][2]


Users can follow the video (need to be updated) to analyze the input Sanger sequencing files for HLA typing.

**PS:** We are still in the process of making the video.

Or users can also detail steps described below to perform the analysis.

### Analysis steps:

#### Load ABIF files
Users can click the “open new file” icon at toolbar to load the input files. During the loading process, information of imported files is shown in the ‘Open File’ window (Figure 3). To utilize the automatic extraction function, the file name should formatted as: [sample name]\_[gene]\_[exon region and strand direction]\_[sequencer ID] (e.g., RB16002353_A_2R_A02 for sample name: RB16002353, gene: A, exon: 2, strand direction: Reverse, sequencer id: A02). For GSSP file, the file name should formatted as: [sample name]\_[gene]\_[GSSP name]\_[sequencer ID]. If ambiguous nominations of input files cause improper information extraction, users can modify names of input files by choosing correct information from the corresponding drop-down list. User can also delete the files by choosing the file in front of file details and click “Delete Chosen” button. After reassuring files information, users can performance the analysis by click the “Analysis” button.
>**Figure 3** Loading input files
![openFile][3]

**One sample name, one gene.** Files are grouped into samples by the first segment of the file name alone;
a sample carries a single gene. If the same sample name appears with two genes (say `S1_DQA1_2F_x.ab1`
and `S1_DQB1_2F_x.ab1`) they collapse into one sample, the reads are merged against one gene's reference,
and the result is meaningless — with no warning. Import one gene at a time, or keep the gene distinct in
the sample segment.

**Raw sequencer names** (this fork). Some sequencers export a single-segment name like `24B0001-2-A2F.ab1`
(`<sample>-<locus letter><exon><F|R>`). If the four-segment parse fails, the program falls back to this
form and rewrites the name internally to the standard four segments —
`24B0001-2-A2F.ab1` → `24B0001-2_DQA1_2F_-E2-SBT-F.ab1` — so the rest of the pipeline sees a conventional
name. Only the internal name changes; the file on disk is never touched.

This is **off by default** and driven entirely by config — the locus letters are a local lab convention, not
an HLA standard. Add a `[FileNameLocusMap]` section to `config.ini` (see [Configuration](#configuration)):

```ini
[FileNameLocusMap]
A=DQA1
B=DQB1
```

Letters that are not listed, and entries naming a gene absent from the database, are ignored — those files
are reported as unrecognised for you to fill in by hand rather than guessed at.

#### Select sequence files
Afterwards, imported sequence files are integrated based on sample name and gene, and displayed in the pane of Sample List. If a sample is selected, sequence information, electropherogram and candidate allele pairs of this sample will be displayed in the corresponding region of the main window.

#### Check the mismatched positions
Two kinds of mismatch, compatible and non-compatible mismatches, are considered in SOAPTyping. For example, ‘R’ (heterozygotes of ‘A’ and ‘G’) and ‘A’ are a compatible mismatches and ‘A’ and ‘G’ are a non-compatible mismatch. Users need first to disambiguate the non-compatible sites in the forward and reverse sequence and then disambiguate the non-compatible sites in pattern sequence and consensus sequence. These mismatched sites are pointed out in the upper area of the pane of Base Navigator. Users can skip to those positions by clicking on the indication bar and edit bases if needed after examining the electropherogram. To edit a base, click on the site on the electropherogram and input the correct base. Once a base is edited, SOAPTyping will reanalyze this sample and update the allele match list and skip to next mismatched position automatically. If users would like to perform analysis after all mismatched bases are edited, choose ‘Edit Multi’ from the ‘Zoom’ list.

#### Examine the allele match list
By selecting a suitable allele pair in the pane of Allele Match List, the corresponding sequences of this allele pair will be shown in the pane of Sequence Display Region. Mismatched sites between pattern sequence and allele pair sequences are highlighted in red in ‘Type Result’ row and shown in the lower area in the pane of Base Navigator. Usually, there are one or serval allele pairs matched to the pattern sequence without any mismatches. But ~0.5% samples may not have a perfect match between the pattern sequence and allele pair sequences in the HLA databases due to the new types or other reasons. Users should make sure the combination of allele pair sequences are perfect matched to pattern sequence before generating results.

#### Using GSSP prediction system to slove the ambiguity
GSSP prediction system is used to resolve ambiguity, in which ambiguity means there are multiple candidate allele pairs that have no mismatches. To use a new GSSP, users need to add it to the database (see Database updates section below), otherwise, SOAPTyping cannot recognize it. Suitable GSSPs are found in SOAPTyping if an allele pair is marked as ‘Yes’ in the ‘GSSP’ column in the pane of the Allele Match List. To check GSSP information, users could right-click on the allele pair and choose ‘Show GSSP Z Code’. After resequencing to obtain ABIF files of GSSPs, users could import corresponding sequence files applied to resolve the ambiguity. SOAPTyping will search the candidate allele pairs for each GSSP file and users need to choose a suitable allele pair and edit bases if mismatched sites exist. Finally, users could click on ‘Combined’ under the sample will show the ultimate HLA typing result after all GSSP files have been examined.

#### Mark sample analysis stat
Once sequence files of a sample are imported, SOAPTyping will automatically mark samples status based on sequencing quality of input files and match conditions of pattern sequence and candidate allele pairs. An icon indicating current status is shown before the sample name in the pane of Sample List. Users can also mark the sample as ‘Pending’, ‘Reviewed’ and ‘Approved’ in accordance with the analysis progress. When a defective sample comes up or analysis is not complete, it may be suitable to mark the sample as ‘Pending’ for subsequent analysis. If the typing result is reviewed, such a sample can be marked as ‘Reviewed’. If typing results is affirmed, such a sample can be labeled as ‘Approved’. The status also can be canceled by choosing ‘Unlock’. All samples can be marked as ‘Reviewed’ or ‘Approved’ simultaneously by clicking on the corresponding button in the toolbar while marking ‘Pending’ is only allowed for single sample.

#### Save and import unfinished jobs
SOAPTyping offers two solutions to save the results. One solution is to save results of an individual sample by a right-click on this sample in the pane of Sample List and then choosing options from “Quick Save”, “Quick Save and Clear” or “Quick Save by Date”. Another solution is clicking on the “Save” button in the toolbar to save the analysis outcome of multiple samples. Each sample gets a subdirectory holding the original sequence files and the intermediate data produced during analysis. For subsequent analysis, users can import saved files by clicking on the “Load” button (Figure S3). SOAPTyping will then search all analysis files of the day and import them, in which the search scope also can be determined by date and names of ABIF files.

In this fork the archive root defaults to `~/Documents/SOAPTyping` rather than a `Result` directory next to
the executable, and it is user-configurable (`path/ResultDir`, settable from the UI). Archives are the
user's own output — they must survive a reinstall, be reachable in Finder, and not live inside a signed
application bundle.

#### Export reports
To export reports, users could click on the corresponding button in the pane of Toolbar and the window of ‘Produce report’ will appear. Users can name reports and the output directory. When ‘Ignore Indel’ is selected, alleles that contain indels would be excluded. The ‘Allele Count’ option is to control numbers of the output alleles, otherwise all alleles without mismatches will be exported by default. A report example is demonstrated in Figure 4.
>**Figure 4** report demo.
![reportDemo][4]

## Where the program keeps its data

Nothing writable lives inside the application bundle. It is code-signed (writing into it breaks the
signature, and notarised distribution would then be refused by Gatekeeper), it may sit in `/Applications`
where it is not writable anyway, and an upgrade replaces the bundle wholesale — anything written inside
would be lost. The bundle ships only read-only seed data.

| What | Where | Notes |
| :--- | :--- | :--- |
| Database (working copy) | `<AppData>/DataBase/SoapTypingDB.db` | Seeded from the bundle on first run; never overwritten afterwards |
| Configuration | `<AppData>/config.ini` | |
| Logs | `<AppData>/log/` | |
| Saved archives | `~/Documents/SOAPTyping` | Configurable — `path/ResultDir` |

`<AppData>` is `QStandardPaths::AppDataLocation`:

- macOS — `~/Library/Application Support/SoapTyping`
- Windows — `C:/Users/<user>/AppData/Roaming/SoapTyping`

### Configuration

`config.ini` is written by `QSettings`, which parses the file into key/value pairs and rewrites it whole on
every change. **Comments do not survive** — the program records a directory or a threshold and your comments
are gone. That is why the built-in documentation lives in a `[FileNameLocusMapHelp]` section as ordinary
keys: QSettings preserves keys it does not recognise, so the help text survives every rewrite. The section
is rewritten on each launch to stay in step with the program; it is documentation only and enables nothing.

Values you set by hand are safe — QSettings keeps every key, including ones it has never seen. Only
comments and layout are lost.

Note that `;` and `#` start a comment in INI syntax and cannot appear in a value. This is why the locus map
is a section with one entry per line rather than a single packed string: `A:DQA1;B:DQB1` would be silently
truncated at the semicolon.

| Key | Meaning |
| :--- | :--- |
| `[FileNameLocusMap]` | Locus letter → gene, for raw sequencer file names. Empty by default |
| `path/ResultDir` | Archive root for Save/Load |
| `path/ReportDir` | Default report output directory |
| `Set/QualThreshold`, `Set/FThreshold` | Base-quality and heterozygous peak-ratio thresholds |

## Differences from upstream

Analysis and typing logic are untouched; results should match upstream given the same database.

- **Qt 6.9+** (from Qt 5.11). `QStringRef`→`QStringView`, `QRegExp`→`QRegularExpression`,
  `insertMulti`→`QMultiMap::insert`, `setCodec`→`setEncoding`, `stateChanged`→`checkStateChanged`, and the
  removal of the `currentIndexChanged(QString)` overload.
- **Writable data moved out of the bundle** into `AppDataLocation`; archives default to `~/Documents/SOAPTyping`
  and are configurable. The packaged app never writes to itself, so its signature stays valid.
- **`package_mac.sh`** — one-step build, deploy, sign, verify.
- **Raw sequencer file names** are normalised at import, driven by `[FileNameLocusMap]`. Off by default.
- **UI** — line-style SVG toolbar icons, dialogs converted from fixed geometry to layout managers, a
  restyled stylesheet.
- **Database excluded from git.** The repository is therefore not self-contained; see
  [Getting the database](#getting-the-database).
- Assorted bug fixes: an out-of-range crash in `saveFile` on non-standard names, Load resolving archive
  paths relative to the archive rather than the working directory, panels not refreshing after
  Load/Delete, and the GSSP Info dialog's `Exon` column reading the value from the database instead of a
  hard-coded constant.

## Utilities
### Database update
SOAPTyping offers database updates function to cater to the situation of frequent update of HLA alleles. Before updating the database, users could download the latest release of compressed alignments file (‘zip’ format, e.g., Alignments_Rel_3260.zip) of IMGT/HLA database via its FTP directory (ftp://ftp.ebi.ac.uk/pub/databases/ipd/imgt/hla/). After decompressing the downloaded zip files, users can get an ‘alignments’ folder which contains genomics sequence alignments, nucleotide sequence alignments and protein sequence alignments files for each locus. Then users can select the ‘alignments’ folder using ‘Browser’ button on the right of the ‘All Nuc File:’ in the database update window (Figure S5).
>**Figure 5** Database update.
![databaseUpdate][5]


Additionally, if users want to update the GSSP information, text file contains the GSSP information should be prepared manually, examples are illustrated in Figure 6. Another way to update the GSSP information is filling the GSSP information in the corresponding fields in the ‘Insert GSSP’ window (Figure 7).
>**Figure 6** GSSP update information.
![gsspUpdate][6]

>**Figure 7** Insert GSSP information.
![gsspInsert][7]

### Allele alignment
SOAPTyping supplies a set of utilities to assist the analysis. (1) Setting analysis threads. Click on the ‘Setting’ button (Fig S3) and choose ‘Set Thread’ to set a suitable number of threads to accelerate analysis. (2) Customizing the exon region for analysis. Click on the ‘Setting’ button and choose ‘Set Exon Trim’ to excluded the bases of both ends of the exon, excluded parts are not considered in analysis. (3) Alleles alignment. Click on the ‘Allele Alignment’ button (Figure 1) to invoke the alignment tool, users can choose a locus from the ‘Genes’ drop-down list and all the available alleles of this locus will be listed in the panel below. The alignment result will be displayed after the alleles of interest are chosen. (Figure 8)

>**Figure 8** Allele alignment.
![alleleAlignment][8]

  [1]: https://raw.githubusercontent.com/BGI-flexlab/SOAPTyping/master/doc/images/mainUI.png
  [2]: https://raw.githubusercontent.com/BGI-flexlab/SOAPTyping/master/doc/images/propositionalWorkflow.png
  [3]: https://raw.githubusercontent.com/BGI-flexlab/SOAPTyping/master/doc/images/openFile.png
  [4]: https://raw.githubusercontent.com/BGI-flexlab/SOAPTyping/master/doc/images/reportDemo.png
  [5]: https://raw.githubusercontent.com/BGI-flexlab/SOAPTyping/master/doc/images/databaseUpdate.png
  [6]: https://raw.githubusercontent.com/BGI-flexlab/SOAPTyping/master/doc/images/gsspUpdate.png
  [7]: https://raw.githubusercontent.com/BGI-flexlab/SOAPTyping/master/doc/images/gsspInsert.png
  [8]: https://raw.githubusercontent.com/BGI-flexlab/SOAPTyping/master/doc/images/alleleAlignment.png
