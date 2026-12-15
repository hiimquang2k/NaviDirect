using System;
using System.IO;
using System.IO.MemoryMappedFiles;
using System.Text;
using System.Linq;
using System.Collections.Generic;
using System.Diagnostics;
using System.Windows;
using System.Windows.Controls;
using System.Windows.Media;
using System.Windows.Threading;
static class Compatibility {
 // Inspect the on-disk PE export directory. Never load a game DLL in the manager.
 public static bool Api(string path){
  try{using(var stream=File.OpenRead(path))using(var r=new BinaryReader(stream)){
   Func<long,uint> u=pos=>{stream.Position=pos;return r.ReadUInt32();};
   if((u(0)&65535)!=0x5A4D)return false;
   long pe=u(60);
   if(u(pe)!=0x4550||(u(pe+4)&65535)!=0x8664||(u(pe+24)&65535)!=523)return false;
   uint count=u(pe+4)>>16;
   long sections=pe+24+(u(pe+20)&65535);
   if(count>96||count==0)return false;
   Func<uint,long> offset=rva=>{
    for(int j=0;j<count;j++){
     long section=sections+40*j;uint start=u(section+12);
     if(rva>=start&&rva-start<u(section+16))return (long)u(section+20)+rva-start;
    }throw new InvalidDataException();};
   long directory=offset(u(pe+136));uint names=u(directory+24);
   if(names<5||names>4096)return false;
   long table=offset(u(directory+32));
   var need=new HashSet<string>{"ffxCreateContext","ffxDestroyContext","ffxQuery","ffxConfigure","ffxDispatch"};
   for(int i=0;i<names;i++){
    stream.Position=offset(u(table+4*i));var b=new StringBuilder();
    for(int j=0;j<80;j++){byte c=r.ReadByte();if(c==0){need.Remove(b.ToString());break;}b.Append((char)c);}
   }
   return need.Count==0;
  }}catch(Exception){return false;}
 }
 public static string Detect(Game g){
  try{
   string loader=Path.Combine(g.Dir,Provider.Loader);
   if(!File.Exists(loader))return File.Exists(Path.Combine(g.Dir,"amd_fidelityfx_dx12.dll"))?"Single FidelityFX DX12 DLL  /  unsupported":"No split DX12 loader";
   if(!Api(loader))return "Unrecognized DX12 loader exports";
   string v=FileVersionInfo.GetVersionInfo(loader).FileVersion??"unknown";
   return "FidelityFX DX12  "+v+"    /    SR "+(Api(Provider.Target(g,0))?"detected":"missing API")+"    /    FG "+(Api(Provider.Target(g,1))?"detected":"missing API");
  }catch{return "Unable to inspect FidelityFX files";}
 }
 public static string PathFor(Game g){
  ulong key=14695981039346656037UL;
  foreach(char c in g.Exe)key=unchecked((key^(ulong)(c>='A'&&c<='Z'?c+32:c))*1099511628211UL);
  return Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.LocalApplicationData),"NaviDirect","Profiles",key.ToString("x16")+".ini");
 }
 internal static string Read(int pid,string channel){
  try{using(var map=MemoryMappedFile.OpenExisting(@"Local\NaviDirect."+pid+"."+channel,MemoryMappedFileRights.Read))
   using(var view=map.CreateViewAccessor(0,512,MemoryMappedFileAccess.Read)){
    int seq=view.ReadInt32(0);if(seq==0||(seq&1)!=0)return "Waiting";
    byte[] buf=new byte[508];view.ReadArray(4,buf,0,508);
    if(seq!=view.ReadInt32(0))return "Updating";
    return Encoding.ASCII.GetString(buf).Split('\0')[0];
   }}catch(FileNotFoundException){return "No provider signal";}catch{return "Status unavailable";}
 }
 public static string State(Game g){
  try{foreach(var p in Process.GetProcessesByName(Path.GetFileNameWithoutExtension(g.Exe)))using(p){
   if(!String.Equals(p.MainModule.FileName,g.Exe,StringComparison.OrdinalIgnoreCase))continue;
   return "SR    "+Read(p.Id,"sr")+"\nFG    "+Read(p.Id,"fg");
  }}catch{return "Cannot read game process";}
  return "Waiting for "+Path.GetFileName(g.Exe);
 }
 internal static void Save(string file,string[] keys,CheckBox[] checks){
    Directory.CreateDirectory(Path.GetDirectoryName(file));
    string tmp=file+"."+Guid.NewGuid().ToString("N");
    try{
     File.WriteAllLines(tmp,new[]{"[Game]"}.Concat(keys.Select((k,i)=>k+"="+(checks[i].IsChecked==true?"1":"0"))),Encoding.ASCII);
     if(File.Exists(file))File.Replace(tmp,file,null);else File.Move(tmp,file);
    }finally{if(File.Exists(tmp))File.Delete(tmp);}
 }
 static TextBlock Text(string s,int size){return new TextBlock{Text=s,FontSize=size,TextWrapping=TextWrapping.Wrap,Margin=new Thickness(0,5,0,7),Foreground=Brushes.WhiteSmoke};}
 static Button ActionButton(string text){return new Button{Content=text,Padding=new Thickness(12,7,12,7),Margin=new Thickness(0,6,10,0)};}
 public static void Open(Window owner,Game g){
  var panel=new StackPanel{Margin=new Thickness(22)};
  var w=new Window{Title="NaviDirect   /   "+g,Width=505,SizeToContent=SizeToContent.Height,WindowStartupLocation=WindowStartupLocation.CenterOwner,Owner=owner,Background=owner.Background,Content=panel,ResizeMode=ResizeMode.NoResize};
  panel.Children.Add(Text("Game profile",21));panel.Children.Add(Text(Detect(g),13));
  panel.Children.Add(Text("Adaptive 4.17 and NaviFrame 1.0 use automatic fallback. Overrides take effect on the next game launch.",13));
  string file=PathFor(g);string[] lines=File.Exists(file)?File.ReadAllLines(file):new string[0];
  string[] keys={"OriginalSR","OriginalFG","FlipMotionY","UseHudless"};
  string[] titles={"Use AMD upscaling only","Use AMD frame generation only","Flip motion vector Y for custom providers","Use the game’s HUD-free image when available"};
  var checks=new CheckBox[4];
  for(int i=0;i<4;i++){
   var c=checks[i]=new CheckBox{Content=titles[i],Margin=new Thickness(0,6,0,6),Foreground=Brushes.WhiteSmoke,IsChecked=lines.Contains(keys[i]+"=1")||(i==3&&!lines.Contains(keys[i]+"=0"))};panel.Children.Add(c);
  }
  var buttons=new StackPanel{Orientation=Orientation.Horizontal};
  var save=ActionButton("Save profile");var pin=ActionButton("Pin live status");
  buttons.Children.Add(save);buttons.Children.Add(pin);panel.Children.Add(buttons);
  var msg=Text("Saved per executable in Local AppData.",12);panel.Children.Add(msg);
  save.Click+=delegate{
   try{
    Save(file,keys,checks);
    msg.Text="Saved for the next launch.";msg.ToolTip=file;
   }catch(Exception e){msg.Text=e.Message;}
  };
  string last=State(g);var changed=DateTime.UtcNow;var live=Text(last,14);live.Foreground=Brushes.Aquamarine;panel.Children.Add(live);
  panel.Children.Add(Text("Counts show recorded dispatches. Pin over a windowed or borderless game. Exclusive fullscreen can hide the panel.",12));
  Window hud=null;TextBlock tiny=null;
  var timer=new DispatcherTimer{Interval=TimeSpan.FromSeconds(1)};
  timer.Tick+=delegate{var next=State(g);if(next!=last){changed=DateTime.UtcNow;last=next;}
   live.Text=next+(next.Contains("#")&&(DateTime.UtcNow-changed).TotalSeconds>5?"\nNo new counts for 5 s":"");if(tiny!=null)tiny.Text=live.Text;};
  pin.Click+=delegate{
   if(hud!=null){hud.Activate();return;}
   tiny=Text(live.Text,13);tiny.Margin=new Thickness(10);
   hud=new Window{Title="NaviDirect   /   "+g,Topmost=true,Width=410,SizeToContent=SizeToContent.Height,ResizeMode=ResizeMode.NoResize,Background=owner.Background,Content=tiny,ShowActivated=false};
   hud.Closed+=delegate{hud=null;tiny=null;if(!w.IsVisible)timer.Stop();};hud.Show();
  };
  w.Closed+=delegate{if(hud==null)timer.Stop();};timer.Start();w.Show();
 }
}
