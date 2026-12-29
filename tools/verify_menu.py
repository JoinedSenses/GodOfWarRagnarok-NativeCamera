"""Verify the generated chunk, fixed placement guards and reset closures."""
import sys
from pathlib import Path
from lua_chunk import Reader, OFFSET, SIZE, OP
raw=Path(sys.argv[1]).read_bytes()
original=raw[OFFSET:OFFSET+SIZE]
# Re-verify the actual game's Toggle module, not just the mock below.
# The supported WAD contains this exact class with a boolean Off/On
# default list, callback fields, and a native SetDefault/ForceSetValue path.
toggle=Reader(raw[0x4e837ab:0x4e837ab+25009]).chunk()
assert 'Toggle' in toggle['const'] and 'SetDefault' in toggle['const']
init=toggle['protos'][8]
assert all(v in init['const'] for v in ('Settings','Off','On','Value','Default','Get','Set'))
assert any(v is False for v in init['const']) and any(v is True for v in init['const'])
assert 'ForceSetValue' in toggle['protos'][38]['const']
assert '_Set' in toggle['protos'][22]['const']
# Confirm that the reference UI uses the native pause flag for the
# weapons/map menu, rather than relying on the controller button mapping.
global_menu=Reader(raw[0x50266a3:0x50266a3+140357]).chunk()
assert {'GlobalPauseMenu','GlobalSettings','shellLoad'}<=set(global_menu['protos'][10]['const'])
assert {'Weapons','Armor','Map'}<=set(global_menu['protos'][146]['const'])
for index,enabled in ((128,True),(129,False)):
    proto=global_menu['protos'][index]
    assert 'ShouldShowPauseWorld' in proto['const']
    code=proto['code']
    setter=code[6]
    assert OP[setter&63]=='GETTABUP' and proto['const'][(setter>>14)&255]=='SetInPauseMenu'
    assert OP[code[7]&63]=='LOADBOOL' and bool((code[7]>>23)&511)==enabled
    assert OP[code[8]&63]=='CALL'
patched=Path(sys.argv[2]).read_bytes()
a=Reader(original).chunk()['protos'][5]
b=Reader(patched).chunk()['protos'][5]
n=len(b['code'])-len(a['code'])
assert b['code'][:len(a['code'])-1]==a['code'][:-1] and b['code'][-1]==a['code'][-1]
assert b['const'][:len(a['const'])]==a['const']
assert b['stack']==86 and len(b['lines'])==len(b['code'])
assert b['lines'][:len(a['lines'])-1]==a['lines'][:-1] and b['lines'][-1]==a['lines'][-1]
assert len(b['protos'])==len(a['protos'])+1
child=b['protos'][-1]
assert child['upvalues']==[(1,76),(1,77)] and child['stack']==3 and child['function_header'][-2:]==b'\x01\x00'
assert [OP[w&63] for w in child['code']]==['GETUPVAL','MOVE','CALL','GETUPVAL','CALL','RETURN']
const_added=b['const_end']-a['const_end']-4*n
proto_added=b['proto_end']-a['proto_end']-4*n-const_added
edits=[
 (a['start']+10,1,1), (a['code_count'],4,4),
 (a['code_start']+4*(len(a['code'])-1),0,4*n),
 (a['const_count'],4,4), (a['const_end'],0,const_added),
 (a['proto_count'],4,4), (a['proto_end'],0,proto_added),
 (a['line_count'],4,4), (a['line_end']-4,0,4*n)
]
shift=0; reverse=[]
for pos,removed,added in edits:
 reverse.append((pos+shift,added,original[pos:pos+removed])); shift+=added-removed
restored=patched
for pos,added,old in reversed(reverse): restored=restored[:pos]+old+restored[pos+added:]
assert restored==original
code=b['code'][len(a['code'])-1:-1]
ks=b['const']
def lua_type(v):
    return 'table' if isinstance(v,(dict,list)) else 'nil' if v is None else 'function' if callable(v) else 'number' if isinstance(v,(float,int)) else 'string'
def lua_get(table,key):
    if isinstance(table,list):
        i=int(key)-1
        return table[i] if 0<=i<len(table) else None
    return table.get(key)
def item(i):
    return f'nativeCameraToggle_{i}' if i==4 else f'nativeCameraSlider_{i}'
def execute(slots,anchor="normal"):
    # Use actual internal Item keys. Insert an unrelated item ahead of the
    # header to ensure the code finds a runtime anchor rather than index 33.
    camera=[{'Item':'Extra'},{'Item':'graphicsSettings'},{'Item':'CameraSettings'},
            {'Item':'invertYAxisToggle'},{'Item':'motionReductionSettings'},
            {'Item':'duplicate'},{'Item':'duplicate'}]
    if anchor=="missing": camera=[v for v in camera if v["Item"]!="CameraSettings"]
    if anchor=="duplicate": camera.append({"Item":"CameraSettings"})
    initial_camera=[v["Item"] for v in camera]
    audio=[{'Item':'VolumeSettings'},{'Item':'other'}]
    regs={0:{'_activationListItems':{},'_allSettingsInfoEntries':{'CameraSettings':camera,'AudioSubtitlesSettings':audio}}}
    reset_events=[]; failed=[]
    def callback(i,verb):
        if verb=='Default': return lambda: False if i==4 else 73 if i==0 else 0
        if verb=='Get': return lambda: True if i==4 else 70
        if verb=='Set': return lambda value: reset_events.append(('set',i,value))
        if verb=='Reset': return lambda: reset_events.append(('reset',i))
        if verb=='Missing': return lambda: failed.append(i)
    callbacks={f'NativeCamera_{verb}_{i}':callback(i,verb)
        for i in slots for verb in ('Get','Set','Default','Reset','Missing')}
    def slider_new(self,options):
        # Model the verified game's Slider:SetDefault: call Default then Set.
        def native_default(slider): slider['Set'](slider['Default']())
        return {**options,'SetDefault':native_default}
    def toggle_new(self,options):
        # Native Toggle:init supplies localized Off/On boolean choices
        # when Settings is omitted. Numeric 0/1 would be invalid here.
        assert set(options)=={'Name','Default','Get','Set'}
        assert type(options['Default']()) is bool and type(options['Get']()) is bool
        def native_default(toggle): toggle['Set'](toggle['Default']())
        return {**options,'SetDefault':native_default,'Settings':[False,True]}
    def insert(t,i,v): t.insert(int(i)-1,v)
    ups={3:{**callbacks,'table':{'insert':insert},'type':lua_type},4:{'SettingAvailabilityLocations':{'All':123}},8:{'Video_SettingsList_IsDisabled':object()},9:{'Toggle':{'New':toggle_new}},10:{'Slider':{'New':slider_new}}}
    pc=0; pending_closures=[]
    while pc<len(code):
        word=code[pc]; op=OP[word&63]; r=(word>>6)&255; x=(word>>23)&511;y=(word>>14)&511; bx=(word>>14)&262143
        pc+=1
        if op=='LOADK': regs[r]=ks[bx]
        elif op=='MOVE': regs[r]=regs[x]
        elif op=='GETTABLE': regs[r]=lua_get(regs[x],regs[y])
        elif op=='GETTABUP': regs[r]=ups[x].get(regs[y])
        elif op=='SETTABLE': regs[r][regs[x]]=regs[y]
        elif op=='NEWTABLE': regs[r]=[] if x==1 else {}
        elif op=='SETLIST': regs[r].extend(regs[r+j] for j in range(1,x+1))
        elif op=='TEST':
            if bool(regs[r])!=bool(y): pc+=1
        elif op=='EQ':
            if (regs[x]==regs[y])!=bool(r): pc+=1
        elif op=='LEN': regs[r]=len(regs[x])
        elif op=='ADD': regs[r]=regs[x]+regs[y]
        elif op=='FORPREP': regs[r]-=regs[r+2]; pc+=bx-131071
        elif op=='FORLOOP':
            regs[r]+=regs[r+2]
            if regs[r]<=regs[r+1]:
                regs[r+3]=regs[r]; pc+=bx-131071
        elif op=='CLOSURE':
            assert bx==len(a['protos'])
            captures={}
            def reset(self,c=captures):
                # Execute the two CALLs verified in the actual child above.
                c[0](self); c[1]()
            regs[r]=reset; pending_closures.append(captures)
        elif op=='JMP':
            if r:
                assert r==77 and bx==131071
                for c in pending_closures: c.update({0:regs[76],1:regs[77]})
                pending_closures=[]
            pc+=bx-131071
        elif op=='CALL':
            result=regs[r](*(regs[r+j] for j in range(1,x)))
            # A Lua callee uses the shared stack at and above the CALL
            # base. Treat those caller registers as clobbered by the callee.
            for k in list(regs):
                if k>=r: del regs[k]
            if y==2: regs[r]=result
        else: raise AssertionError(op)
    assert not pending_closures
    expected_camera=initial_camera.copy()
    if anchor=="normal":
        expected_camera[3:3]=[item(i) for i in sorted(slots)]
    assert [v['Item'] for v in camera]==expected_camera
    assert [v['Item'] for v in audio]==['VolumeSettings','other']
    assert sorted(failed)==(sorted(slots) if anchor!="normal" else [])
    options=regs[0]['_activationListItems']
    if anchor!="normal":
        assert not options
        return
    for i in slots:
        opt=options[item(i)]
        if i in (2,3):
            row=next(r for r in camera if r['Item']==item(i))
            expected_label='Camera Vertical Offset' if i==2 else 'Camera Horizontal Offset'
            assert row['Text']==expected_label
        # Tooltip/default query is side-effect free. Explicit Reset invokes
        # original native SetDefault then only this slider's Reset callback.
        before=len(reset_events); opt['Default'](); assert len(reset_events)==before
        opt['SetDefault'](opt)
        expected=False if i==4 else 73 if i==0 else 0
        assert reset_events[-2:]==[('set',i,expected),('reset',i)]
        if i==4:
            assert type(reset_events[-2][2]) is bool
            opt['Set'](not expected)
            assert reset_events[-1]==('set',i,not expected)
for slots in (list(range(5)),[0,2,4],[1],[4],[]): execute(slots)
execute(list(range(5)),"missing")
execute(list(range(5)),"duplicate")
print(f"Parsed {n} inserted instructions; byte-for-byte recovery, fixed camera order, missing/duplicate anchor guards, callback guards, call-frame clobbering, native boolean toggle and reset verified.")
