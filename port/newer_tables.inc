static u32 nx_digest(const void *p,u32 size){
    const u8 *data=p;
    u32 h=2166136261u;
    for(u32 i=0;i<size;i++)h=(h^data[i])*16777619u;
    return h;
}
void nx_check_theme(unsigned theme,const void *palette){
    nx_log("Newer theme",theme);
    nx_log("Newer tiles",nx_digest((void*)0x86000000,0x3000));
    nx_log("Newer block sprites",nx_digest((void*)0x86405e00,0x2300));
    nx_log("Newer particles",nx_digest((void*)0x86408200,0x800));
    nx_log("Newer palette",nx_digest(palette,0x400));
}
// Data offsets for the verified Newer 1.19 output. Only import values,
// never overlay code or DS pointers. Both overlays are uncompressed.
static void newer_tables(void){
    const u8 *rom=nx_rom+33554432;
    const u32 *fat=(const u32*)(rom+((const u32*)rom)[18]);
    unsigned matched=0;
    for(unsigned i=0;i<3149;i++){
        if(newer_file(i)==rom+fat[2*i] && ((const u32*)(nx_rom+((u32*)nx_rom)[18]))[2*i+1]==33554432+fat[2*i+1])
            matched++;
    }
    nx_log("Newer mounted files",matched);
    nx_log("Newer player animations",nx_digest(newer_file(1893),fat[3787]-fat[3786]));
    nx_log("Newer opening tiles",nx_digest(newer_file(2855),fat[5711]-fat[5710]));
    const u8 *level=rom+fat[0],*world=rom+fat[36];
    const u8 *main=rom+((const u32*)rom)[8];
#define IMPORT(name,offset,bytes) do { extern u8 name[];memcpy(name,level+offset,bytes); }while(0)
    IMPORT(gBg1LineScrollRowListIndices,0x2f69c,152);
    IMPORT(gBg3LineScrollRowListIndices,0x2f734,152);
    IMPORT(gEntryOffsetsFileIds,0x2f8e4,304);
    IMPORT(gEntryDataFileIds,0x2fa14,304);
    IMPORT(gTileFlagFileIds,0x2fb44,304);
    IMPORT(gTileFlagsBelow100,0x2fda4,1024);
    IMPORT(gBg1ScreenPaletteIndices,0x30cd8,76);
    IMPORT(gBg1CharFileIds,0x30d74,304);
    IMPORT(gBg2CharFileIds,0x30ea4,304);
    IMPORT(gBg3CharFileIds,0x30fd4,304);
    IMPORT(gBg3ScreenFileIds,0x31104,304);
    IMPORT(gBg1ScreenFileIds,0x31234,304);
    IMPORT(gFirstPaletteFileIds,0x31364,304);
    IMPORT(gCyclePaletteFileIds,0x31494,304);
    IMPORT(gSecondPaletteFileIds,0x315c4,304);
    IMPORT(gBg2ScreenFileIds,0x316f4,304);
    // ObjectKindRow contains no pointers. This includes the nonzero
    // activation bounds for the patch's extra prizes (sprite 18).
    IMPORT(gKindIndexRows,0x2cbbc,326*20);
#undef IMPORT
    extern u8 gWorld1NodePositionsAndReveals[],gWorld5NodePositionsAndReveals[];
    extern u8 gWorld6Nodes[],gWorld8Nodes[],gWorldFileIds[];
    extern const u8 *gWorld6ScriptPairs[],*gWorld8ScriptPairs[];
    memcpy(gWorldFileIds,world+0x1c4b4,512);
    // Keep the native links in each node. Only these fields differ.
    memcpy(gWorld6Nodes+103,world+0x1b3c8+103,2);
    gWorld6Nodes[127]=world[0x1b3c8+127];
    gWorld6Nodes[139]=world[0x1b3c8+139];
    memcpy(gWorld8Nodes+139,world+0x1b110+139,2);
    gWorld1NodePositionsAndReveals[296]=world[0x1bf14+296];
    gWorld1NodePositionsAndReveals[298]=world[0x1bf14+298];
    gWorld5NodePositionsAndReveals[176]=world[0x1c6b4+176];
    gWorld5NodePositionsAndReveals[200]=world[0x1c6b4+200];
    gWorld6ScriptPairs[1]=main+0x34eec;
    gWorld8ScriptPairs[2]=main+0x34f00;
    nx_log("Newer world files",nx_digest(gWorldFileIds,512));
    nx_log("Newer 1-1",nx_digest(newer_file(822),1856));
    nx_log("Newer SDAT",nx_digest(newer_file(134),5725316));
}
