# Original store definition

Recovered directly from the provided I, Oracle IPA at Payload/ioracle.app/data/xml_bin/store_def.bin. Size 3244 bytes; SHA256 34583ad3e0b6103fd7b718ce0475ebc5eb0985afa27b73a1c594fbdf343b3ef2. The original reader consumes the full binary layout. Portable reader is in HydraLegacy sys/store/StoreData.h. ARMv7 methods: StoreData::read 0x1d9480; VirtualCurrency::read 0x1d8144; ItemGroup::read 0x1d904c; StoreItem::read 0x1d8e90; StoreIphone::CreateInventory 0x1da2f8; ServerPoller::storedefDownloaded 0x1988e8 calls CreateInventory at 0x1989b8. The remote file updates inventory definitions rather than containing individual player inventory.

Prefix com.bigbluebubble.ioracle.; currencies rubies and real. Groups:
- buildings: 12 items with prices 25,50,75,100,150,200,400,600,800,1000,2000,5000 rubies; item IDs 0..11.
- rubies: 6 original pack sizes 100,225,750,2000,7000,20000; raw price integers 99,199,499,999,2499,4999 (likely cents, not verified against historical storefront); platform ID 0 and original product strings.
- lifeline: 4 items everyone_question (10), masters_question (50), everyone_survey1 (10), everyone_survey2 (50).

String format: u32 length inclusive of NUL, bytes, padding to four-byte alignment. Store prefix, currency count/records, group count/records. Currency: name, sheet, sprite, one i32. Group: name, currency, title, sheet, sprite, item count. Item: name,title,desc,anim, six i32 frame,price,max,purchased,amount,id, recursive item vector, platform vector of i32 and string. Numeric names verified via SWIG field getters. Some localization labels are reused remnants; product amount is the numeric field rather than the title key.

No original real-money purchases are connected. The same original catalog is served from the repository asset archive; the parser's interpretation of price units, actual store UI and inventory mutations are still incomplete.

## World rendering

Original atlas bg.xml has 128x64 grass tile cells. Person animations use per-frame hFlip and noloop flags, now retained by HydraLegacy. WorldPreview is a deliberately provisional 5x5 isometric render harness using original grass, plant, walking person and menu icon assets; it displays once startup and question download complete. It is not the original generated terrain, pathfinding or interactive menu system. Missing preview resources leave the original splash available. The CI asset probe checks original catalog values and changing rendered pixels. Android device behavior remains unverified.
