# Журнал решений Git (очищенный индекс)

В этом файле перечислены коммиты исходного исследовательского репозитория. Сами исходные Git-объекты и рабочие файлы не копировались. Авторские имена и локальные метаданные исключены; темы коммитов оставлены для аудита.

| Дата | SHA исходного коммита | Тема |
| --- | --- | --- |
| 2026-12-03 | c067e8426680a221f9758670818a2acd56fe8235 | Fix RGMechanicsBinaryLookupGuard hash after CarCountBoundTool.Patch() changed the exe |
| 2026-12-03 | b9cbdda89ab1385f408f2e93b16c0044217fe3fd | Add CarCountBoundTool: build-independent scanner/patcher for the 35-car resolver bound |
| 2026-12-03 | 015d277d792b7495a5aaf4ce2dcd4fa17e04f134 | Add InspectStrBlocks probe; confirm the Quick Race showroom car-name text is a baked texture, not a string table |
| 2026-12-03 | 07375672c77b89003d53b8ad8921fa53f4d8247e | Add replace mode to CarArchiveInstaller/Gui; add RGMechanicsNullGuard for the clean-copy sandbox |
| 2026-12-03 | 41c823fe268a1b3e6ba8b225ae88276af1349108 | Add TEXTURES.BIN mip-count consistency check to CarInstallerCore/GUI |
| 2026-12-03 | fb96d96f3ca46b905b835ae7f16f9a198f7524aa | Isolate copied Sentra texture bank from Mustang archive |
| 2026-12-03 | e470ff9eefcd68582cf5ec7e63abcd020b09eeec | Record installed Mustang mip-count candidate |
| 2026-12-03 | b61e8566423fd433ded63176ce97df78dcbd1789 | Correct Mustang texture mip counts |
| 2026-12-03 | 0b862f6554c3bcddf13b072c9e5a1d6840b17be1 | Record failed Mustang alias test and rollback |
| 2026-12-03 | ecb9fc49c916a022d74bbdb4c2f341021e693bcd | Record installed Mustang badging alias candidate |
| 2026-12-03 | e96209021d161faf775a932ba88afb251ffa8bcf | Isolate Mustang badging texture from Sentra |
| 2026-12-03 | 6911c18dc1150431fc3774d2eae281193ff29ee4 | Correct Mustang texture telemetry pointer |
| 2026-12-03 | 1b09a5a49dcac49227bb4024f40d8211fb9b4efa | Isolate unused Mustang texture key from Sentra |
| 2026-12-02 | dd03936eb3b005247c8c12c696a0d0e9ebc40987 | Clarify Mustang donor mesh status in inventory |
| 2026-12-02 | 1cff56c20d5a4565517203635412e6e96b5cfc30 | Record installed Mustang mesh candidate and verification |
| 2026-12-02 | bcb0597103858bf3b8b2f8801d89fef04702d7e8 | Isolate Mustang mesh keys and document asset inventory |
| 2026-12-02 | 98e15c23ce81f4270cce0f759bdbaa23f38ce4a9 | Document source Mustang mesh limitations |
| 2026-12-02 | dc8e913582520144ca6da8c73a5f156cbe094ff4 | Record installed Mustang isolation candidate |
| 2026-12-02 | d7b53dd5a178244a7fd13f964102ce47f313c73a | Isolate Mustang texture keys and rebase tire pixels |
| 2026-12-02 | 877e7926944a70143c9d7811e935fb734372e4c2 | Record installed Mustang texture bank and verified hash |
| 2026-12-02 | 113590024d5ef8b1a008de2041ee4f6f2bd00594 | Preserve Mustang texture pixels and rebase TPK offsets |
| 2026-12-02 | f3f479a4a338f18459f5f9301b3f95e674abe1de | Isolate Mustang texture resources from Sentra bank |
| 2026-12-02 | efdfb5e603d767bbe88016500c92e6660b3b4ca9 | Split installer logic into CarInstallerCore and add CarArchiveInstallerGui |
| 2026-12-02 | a60b3a8d636891883768555a92400e907273ac64 | Add CarArchiveInstaller: generalized "clone donor + install mod archive" tool |
| 2026-12-02 | 165e07ab70127234aa54e34c2661a4f2fe256f13 | Repair Mustang texture ownership and MINI body LODs |
| 2026-12-02 | 6bedd95945f6d122acb656fbb89e7ecc4e2ede23 | Preserve special car selector key in the profile resolver |
| 2026-12-02 | 1d742c13d99f84b047c5e23fd047efe134291c76 | Fix Acura null guard patch site and document model assembly status |
| 2026-12-02 | 9e36aa5ff959405f44b94629d262a82f90880c9a | Guard Acura render from null wheel pointer |
| 2026-12-02 | 896b6a74a77ee5a8ca4854aea7ef10ee8669411e | Clone SENTRA -> GT500 and install user-supplied Mustang GT500 2010 geometry/textures |
| 2026-12-02 | cd27e42dc6323c487d991f019cab6d1c76f9a537 | Journal: Mustang wheel/headlight verification findings (2026-12-02) |
| 2026-12-02 | e193ea56d9a0795d325a89151da301d75803ab34 | Verify Mustang wheel/headlight/engine render state via NikkiInspect + probe logs; sync stale artifact |
| 2026-12-02 | e1f9a79d932101c04355d5be4cc871599e69018b | Journal: document the real solid-resolver (0x56A130) and the true Mustang crash root cause (FE resource table desync, not a null-check site) |
| 2026-12-02 | 1311da9f66a47853a9962dfff2f9a6d9951b0dc1 | Re-enable COOPERS part-attach in AddonPresentationFix.cpp: disassembled the real solid-resolver and confirmed the mechanism is sound |
| 2026-12-02 | e139a6a855a5966265f005a42378d696c99c1447 | Restore COOPERS and MUSTANG picker rows with one-shot catalog hook |
| 2026-12-02 | b7321b7666e096a2f00c0930e7a16615499400de | Disable TrackLoadWorldNullGuard site17: it suppressed Mustang from the car list entirely |
| 2026-12-02 | 0bccbed7a1400838c55e8a735aae815b7e9ff81c | Add site17 to TrackLoadWorldNullGuard: fix crash selecting Mustang; disable ineffective COOPERS part-attach; study donor binary for COOPERS |
| 2026-12-02 | 2a9f1c5335df4f9653a8176c77f0b373134007a8 | Fix a startup race in CoopersFlagTableGuard.asi that could leave COOPERS/CIVIC with a null flag-table pointer |
| 2026-12-01 | 4909385050e24395fc2f7afad16bc4cb9d1b863d | Fix CarStoreAddonPrototype.asi crashing "create new account" by making its constructor hook one-shot |
| 2026-12-01 | b9eddc5f5337fb2e2063611d8b011eb5ae702e02 | Calibrate Mustang's wheel/dimension hardpoints (estimate, borrowed from COMMODORE96) |
| 2026-12-01 | 78da4286ce43ffe2c9787932aed1d8eace67c5ea | Acura/XMOD_PRESET: diagnose why the body never renders (read-only investigation, no fix applied) |
| 2026-12-01 | 15543a3b1852f0349025ea10c5608d1ab3e743a5 | Clone Mustang's missing wheel/headlight/front-bumper geometry and headlight textures from Sentra |
| 2026-12-01 | 05d0bc8d819e11602a263e87956c7eed6f220bdb | Revert Acura index rebind (body stopped rendering without it); wire up Mustang default wheel/headlight/front-bumper |
| 2026-12-01 | ad412af5c8b0a3c96ea5f52d502fd1f69bfc5e08 | Acura: stop rebinding ride car-index to Integra; fix Mustang tire texture; probe Mustang engine geometry |
| 2026-12-01 | 80d928aa71e6f8dba1f7e4180ca7191e776b42da | Checkpoint: adopt parallel-session artifacts, fix .gitignore before Acura/Mustang work |
| 2026-12-01 | 8ca157626ca689a86dc73b974ef95b550dfe8be0 | Repair the restored Acura preset before render construction |
| 2026-12-01 | 2b6760fff7dd4a070ec70371eeadb4bf0dd82a34 | Record Direct3D startup fix and Acura wheel constructor diagnostics |
| 2026-12-01 | 9d98af7aecec72f7d7b7e9846ea3a15de1a03f1a | Attach Mustang stock engine, expose intro Acura and add GT500 label |
| 2026-12-01 | 9a61e6ad41454abf9989ae1796cf146034548604 | Attach Mustang stock engine, expose intro Acura and add GT500 label |
| 2026-12-01 | 3347c08fe9f34360265ec5367ea62e707bf859ab | Attach Mustang stock engine, expose intro Acura and add GT500 label |
| 2026-12-01 | 29042ccfa23f7f90d95a1ac93b86a1a50eb56c35 | Remove Sentra body overlays and observe native Mustang assembly |
| 2026-12-01 | 7cb05fd71fa03c5cd55874dc550bbc8e0c50c478 | Preserve installed Mustang visuals before removing donor solids |
| 2026-12-01 | 8ddba1b015d4f1bde8d90f7f4a3ab604bdac9dee | Record verified Mustang test installation |
| 2026-12-01 | fac14180f46fbde23ba04d2ec8ba5f072b7c71ab | Pass a null backup path to Windows file replacement |
| 2026-12-01 | f2c7caa0a3ae5751d4078320bbf527d5befed5d8 | Add Shelby GT500 to the 22-car frontend and race paths |
| 2026-12-01 | baa1207901a3a7c77614f855d2c2840078fc5ad9 | Verify opponents move in Honda and MINI races |
| 2026-12-01 | 0e770ac0f58f32ec1826e1a4004ac88be9a0306e | Restore missing stock AI race parameters |
| 2026-12-01 | 4a949a6c4fcf4a1afcef6754b75a844b415ea367 | Record AI selection probe deployment and control run |
| 2026-12-01 | c4b6cfa55ca326992c3f0a84b40badb03428135f | Trace AI road action selection and admission results |
| 2026-12-01 | 168c31bf95e4c2f10dd133153a2673d724760cd1 | Document verified AI goal and action selection chain |
| 2026-12-01 | d3e00f68539dccb1f64e1fa922f43261a709e80f | Record Honda opponent freeze repro |
| 2026-12-01 | b48479a889f4c855748f24fb20510c1c8924cf4b | Log AI opponent action transition inputs |
| 2026-12-01 | e6edfa2107d3c21fc4c8af0e394e28ff2807ccf3 | Record Honda opponent state-gate capture |
| 2026-12-01 | c21e3e9038654511d5f4e0a13644a188d0f36e8b | Trace AI command builder sink calls |
| 2026-12-01 | 075169040968f8a3246486fad465848beddab0c2 | Log AI movement state gates |
| 2026-12-01 | b35ded1ebeab44cbe54041430fb24016dfa2629c | Record working copy AI motion comparison |
| 2026-12-01 | 4aca08d7dc40913fc88643134a2221d9e574454a | Record wrong-install launch log findings |
| 2026-12-01 | e8428ead3ef99a33b2c0f4648dec1191a171abaf | Record restored car catalog modules |
| 2026-12-01 | 6770e346106d4a1586d9fa07e95fc64953548caf | Fix restore manifest replacement |
| 2026-12-01 | 8c3e03e3b13ca26ff5abc071b7fc01fb715d1f10 | Document MINI isolation and core module restore |
| 2026-12-01 | bf7a7eff5946346c55fda05d9960b6937aea0b99 | Record control probe installation |
| 2026-12-01 | aeee21fdd0562d82ec029e0d90e2e880416c6f85 | Add guarded control probe installer |
| 2026-12-01 | 562530fa149d1c175487d3d0873c5fbaf44fbdca | Record AI sink probe and collision observation |
| 2026-12-01 | 218284a449fac37161862ef27fa423f1286ca5e3 | Add passive AI control sink probe |
| 2026-12-01 | 93e913521a00fdff2fb34059e17083fef648c69f | Document AI telemetry and database comparison |
| 2026-12-01 | 5099fec78e6de76608711f109cf66810d6338db2 | Record AI baseline comparison notes |
| 2026-12-01 | f5733c74c2e6e2b624e451db9e4af610af9b513e | Record no post-install game run |
| 2026-12-01 | 665393c6e5dbd32edf27ea4240e0edf988321f69 | Record AI telemetry probe installation |
| 2026-12-01 | 7b83d921ceaf07929b6cafbb2d212a5a81bcfd72 | Add AI opponent telemetry probe |
| 2026-12-01 | 81cc9760800a5b37398798a0f6473790ed074aee | Map AI controller update path |
| 2026-12-01 | d65fea731b964f52cbc8fe0ef53031e1de7066c5 | Decode observer thread instruction |
| 2026-12-01 | c5d5876976951c0a56c3a7c341122af25131140d | Record Dec 1 race AI log findings |
| 2026-12-01 | 8363d17e34453e4aad21852b4de58a6e3693f14c | Record Honda baseline log and restore |
| 2026-12-01 | c9e382ff3ab1cd8a917ae0108de9a98126a0758e | Record safe Honda isolation baseline |
| 2026-12-01 | 8f3eca4196e6e2003857b9cd1ac90b84a5dd4020 | Keep global guard enabled in AI isolation |
| 2026-12-01 | b505a4ba1095bfb8dcde53656d9e874c584255ac | Document Honda stationary opponent log findings |
| 2026-12-01 | acfc1a07a0b837d24331985a743b2fe23848204f | Record active Honda AI isolation baseline |
| 2026-12-01 | 6b05645d0c62aefd64c292cf9269644186b804ae | Record latest Honda opponent control run |
| 2026-12-01 | 0e9d2fe55ebdf639435f93fd9f71d4671b175364 | Fix atomic ASI replacement backup path |
| 2026-12-01 | 962cab5a016ef0327c5cf13713b7a41debccda99 | Track exact pre-test ASI rollback binaries |
| 2026-12-01 | 04de6bd68dc324d36361f545b7a328a6aabcb3f7 | Snapshot installed 21-row ASIs before 22-car test |
| 2026-12-01 | 699f7a0e91e84bc809b846debb0dc4a5e4978827 | Add guarded two-car deployment and rollback |
| 2026-12-01 | bbf98c69cf5bead1f6e78f3f8ff5e33f56e970cd | Record stationary opponent log analysis |
| 2026-12-01 | ad7981449481bf8497fe8a8b3f0d2d79d3ae760a | Build isolated two-car race and profile bridges |
| 2026-12-01 | 1b3daec9e8f45dba31de2de0362fb6323ee2a7ec | Build two-car sidecar candidate for COOPERS and 106 |
| 2026-12-01 | 3b72e595918ef2185282abee1644341d1ce53d03 | Checkpoint before two-car sidecar prototype |
| 2026-12-01 | 828d378d9e0e3c18731ab604fc662192dc85cbd9 | Audit all registered add-on racer records |
| 2026-12-01 | 1ad1b701f84889114dc234362a25bcc542c0959d | Checkpoint before full car type audit utility |
| 2026-12-01 | b6e526e5e77a21ef887dcba80a99c255acd3eb1f | Add experimental lookup bridge for multiple cars |
| 2026-12-01 | 1696a01e6910654178f1917832984dbe039dd625 | Checkpoint before multi-car race bridge implementation |
| 2026-12-01 | de080a8b0ce0f9d30e68b475223bc19e322379eb | Update add-on car guide with current runtime evidence |
| 2026-12-01 | cb43c663d61703de118047f1aa7815b46e07d051 | Checkpoint before addon car guide audit |
| 2026-12-01 | 647535ac5a53f784962241a6594063dfe8863ba1 | Restore COOPERS resource guard logging on new laptop |
| 2026-12-01 | 74d6497eaf136d0886ae214d2a3f76a337043765 | Checkpoint before COOPERS resource guard log path repair |
| 2026-12-01 | 91ec989a95eeae5121b000f45873340a95db93aa | Keep Quick Race guard stable in Honda AI baseline |
| 2026-12-01 | 1f6dac5f240fc990cb975adf25a1e3d279532f48 | Checkpoint before AI isolation plan update |
| 2026-12-01 | 947096a07876d63b71e514d1bee904893c5e1a5e | Restore COOPERS profile row bridge logging on new laptop |
| 2026-12-01 | 8699c526cb2bd1854ef00d316004cdc0fe2eb977 | Restore guarded Quick Race list scan on new laptop |
| 2026-12-01 | 34201d6f6833d5cedf275c343ffeb9beb92342a0 | Checkpoint before Quick Race null guard repair |
| 2026-11-30 | d584aeea843226579d34689ee168bb72988e0904 | Record installed and verified five NFSU profiles |
| 2026-11-30 | 033378807f835732869f40a0033f31764e5712ea | Prepare verified migration of five NFSU profiles |
| 2026-11-30 | acc46f6461661a7cfbbef6f49ceece84fbc5155a | Checkpoint before NFSU save migration |
| 2026-11-30 | 3977a99fcba94002220d1bb2944f92b67273a28d | Record declined UAC and restore test ASIs |
| 2026-11-30 | ef2097787222686dafa1df13943192a638a0c3de | Document and prepare minimal NFSU registry repair |
| 2026-11-30 | 5c223688e0310f6f55e426236abe4dc248fea4c1 | Checkpoint before NFSU registry repair |
| 2026-11-30 | 98312152d3f56a8e4d9520aabfe78bdb6c04f15b | Record active Honda baseline and byte hashes |
| 2026-11-30 | 4c23f7e96690274613ef79eafe13ce7fde2ef546 | Document and stage reversible Honda AI baseline |
| 2026-11-30 | 2e6cc83be180399ae6597971c56117a95084e7e0 | Checkpoint before opponent AI isolation |
| 2026-11-27 | 77fd1b573c222afa8e8fffcf1286ff7b95aa2d34 | Restore race resource for stock and addon cars |
| 2026-11-27 | 1614a6e6368d53d5831702d95f3f759eefaa103f | Record live race logs and opponent behavior gap |
| 2026-11-27 | 711765dc4ee0c009b2d495f02b50c2e2943e73c7 | Document race resource patch and moving opponent issue |
| 2026-11-27 | 9f5bb37295c3fa2eabe4ff4285c2d809c676a14c | Record user race launch and resource bridge test |
| 2026-11-27 | 58f6d21385eb9867bc2ff5a8115e34f8ccf67d15 | Restore missing race resource before object construction |
| 2026-11-27 | 793eb7d274962ecd221fe9e556ea0dd8944eb5cd | Record installation of COOPERS flag table guard |
| 2026-11-27 | 046f89541d48ffd2f8922862e32272ffbc46e505 | Guard null COOPERS flag table during race loading |
| 2026-11-27 | fce8439deeac5bd895475d34fc476352cbe67184 | Record validated row bridge crash reproduction |
| 2026-11-27 | 6b930c8f063160e5dd2b61e7702b88971f2e1999 | Bridge Quick Race COOPERS lookup to sidecar row |
| 2026-11-27 | ea301d5fc09f54d98f69a845de4ce6c7e8a86ab1 | Record repeat race loading crash and backup audit |
| 2026-11-27 | 021088fc53710620e7b67c6c27bdaba3f3827190 | Record installation of profile null guard |
| 2026-11-27 | cab8c59774372f0273fd7aaa1a91571f32600213 | Add targeted Quick Race profile null guard |
| 2026-11-27 | 9a588db7f22101ac227fee203f3c4a7f60416684 | Track 21-row bridge candidate and runtime result |
| 2026-11-27 | f05714121359bffd326bc5b9f155a6b7428a8ce0 | Align installed race bridge with 21-row catalog |
| 2026-11-27 | 274dc53f681fd36e4d604916dec3ad5de3c94b8a | Document bridge sidecar count mismatch |
| 2026-11-27 | 85a11958087e2de51c7f95490d5ef1d45d921673 | Track NFSU car research sources and docs |
