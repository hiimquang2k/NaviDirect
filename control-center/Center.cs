using System;
using System.Linq;
using System.IO;
using System.Windows;
using System.Windows.Controls;
using System.Windows.Media;
using System.Windows.Media.Imaging;
using System.Windows.Markup;
using System.Reflection;
using System.Diagnostics;
using System.Threading.Tasks;
using Microsoft.Win32;
class Center {
 Window w;
 ComboBox games;
 ComboBox[] menus=new ComboBox[2];
 TextBlock[] labels=new TextBlock[2];
 Button apply,restore,refresh,browse;
 TextBlock summary,health,caption;
 int[] current={-1,-1};
 bool loading;
 Game Selected{get{return games.SelectedItem as Game;}}
 T UI<T>(string n)where T:class{return w.FindName(n) as T;}
 // Each menu lists the installed older build first (kept by default), then what this release offers.
 System.Collections.Generic.List<int>[] ids={new System.Collections.Generic.List<int>(),new System.Collections.Generic.List<int>()};
 int Id(int i,int select){return select<0||select>=ids[i].Count?-1:ids[i][select];}
 void Fill(int i,int installed){
  menus[i].Items.Clear();ids[i].Clear();
  if(installed>=0&&!Provider.Offered(i,installed)){ids[i].Add(installed);menus[i].Items.Add("Keep "+Provider.Labels[installed]);}
  foreach(int k in Provider.Offers[i]){ids[i].Add(k);menus[i].Items.Add(k==4+i?"AMD original":Provider.Labels[k]);}
 }
 int[] Desired(){return new[]{current[0]<0?-1:Id(0,menus[0].SelectedIndex),current[1]<0?-1:Id(1,menus[1].SelectedIndex)};}
 static BitmapSource Brand(){
  var visual=new DrawingVisual();
  using(var g=visual.RenderOpen()){
   g.DrawRoundedRectangle(new SolidColorBrush(Color.FromRgb(16,20,29)),null,new Rect(0,0,64,64),13,13);
   g.DrawGeometry(new SolidColorBrush(Color.FromRgb(92,229,191)),null,Geometry.Parse("M8,50 L18,14 28,14 39,34 45,14 56,14 46,50 36,50 24,30 19,50Z"));
  }
  var bmp=new RenderTargetBitmap(64,64,96,96,PixelFormats.Pbgra32);bmp.Render(visual);return bmp;
 }
 public Center(){
  using(var s=Assembly.GetExecutingAssembly().GetManifestResourceStream("layout"))w=(Window)XamlReader.Load(s);
  w.Icon=Brand();w.MaxHeight=SystemParameters.WorkArea.Height;
  games=UI<ComboBox>("Games");apply=UI<Button>("Apply");restore=UI<Button>("Restore");
  summary=UI<TextBlock>("Summary");health=UI<TextBlock>("Health");caption=UI<TextBlock>("GameLabel");
  refresh=UI<Button>("Refresh");browse=UI<Button>("Browse");
  for(int i=0;i<2;i++){
   labels[i]=UI<TextBlock>("Installed"+i);
   menus[i]=UI<ComboBox>("Version"+i);
   Fill(i,-1);
   menus[i].SelectionChanged+=delegate{if(!loading)Update();};
  }
  games.SelectionChanged+=delegate{if(!loading)Scan();};
  browse.Click+=delegate{
   var d=new OpenFileDialog{Title="Select the DX12 game executable",Filter="Game executable|*.exe"};
   if(d.ShowDialog(w)==true){
    var game=new Game(d.FileName);
    Pick(game);Scan();
   }
  };
  apply.Click+=delegate{Commit(false);};restore.Click+=delegate{Commit(true);};
  UI<Button>("Profiles").Click+=delegate{try{if(Selected!=null)Compatibility.Open(w,Selected);}catch(Exception e){MessageBox.Show(w,e.Message);}};
  refresh.Click+=delegate{Detect();};
  w.Loaded+=delegate{Detect();};
 }
 void Pick(Game g){
  Game match=games.Items.Cast<Game>().FirstOrDefault(x=>x.Exe.Equals(g.Exe,StringComparison.OrdinalIgnoreCase));
  if(match==null)games.Items.Add(g);
  games.SelectedItem=match??g;
 }
 async void Detect(){
  Game previous=Selected;
  loading=true;apply.IsEnabled=restore.IsEnabled=refresh.IsEnabled=browse.IsEnabled=games.IsEnabled=false;
  summary.Text="Checking Steam libraries…";
  try{
   var found=await Task.Run(()=>Game.Find());
   games.Items.Clear();
   foreach(var item in found)games.Items.Add(item);
   if(previous!=null)Pick(previous);else if(found.Count>0)games.SelectedIndex=0;
  }catch(Exception e){MessageBox.Show(w,e.Message,w.Title);}
  finally{loading=false;refresh.IsEnabled=browse.IsEnabled=games.IsEnabled=true;Scan();}
 }
 void Scan(){
  loading=true;
  var g=Selected;
  games.ToolTip=g==null?"Select a DX12 executable":g.Exe;
  UI<Button>("Profiles").IsEnabled=g!=null;caption.Text=g==null?"NO MATCH FOUND   ·   BROWSE TO SELECT A GAME":Compatibility.Detect(g);caption.ToolTip=caption.Text;
  for(int i=0;i<2;i++){
   current[i]=-1;menus[i].IsEnabled=false;menus[i].SelectedIndex=-1;
   var label=labels[i];label.Text="Waiting for a game";label.Foreground=Brushes.LightSteelBlue;
   if(g==null)continue;
   try{
    int n=current[i]=Provider.Inspect(g,i);
    label.Text="●   Installed   ·   "+Provider.Labels[n];label.Foreground=new SolidColorBrush(Color.FromRgb(118,226,198));
    Fill(i,n);menus[i].SelectedIndex=ids[i].IndexOf(n)>=0?ids[i].IndexOf(n):0;menus[i].IsEnabled=true;
   }catch(Exception e){label.Text=e.Message;label.Foreground=Brushes.Wheat;}
   label.ToolTip=label.Text;
  }
  loading=false;Update();
 }
 void Update(){
  int[] target=Desired();
  int n=(target[0]!=current[0]?1:0)+(target[1]!=current[1]?1:0);
  int valid=current.Count(k=>k>=0);
  bool running=false;
  try{running=Selected!=null&&Selected.Running();}catch{running=true;}
  health.Text=running?"Close the game to switch":valid==2?(Selected.Witcher?"✓   Compatible files":"Matching files   ·   Untested"):valid==1?"Partial support":"";
  health.Foreground=running||valid!=2?Brushes.Wheat:new SolidColorBrush(Color.FromRgb(105,222,195));
  apply.IsEnabled=!running&&n>0;
  restore.IsEnabled=!running&&valid==2&&(current[0]!=4||current[1]!=5);
  summary.Text=running?"Close the game, then refresh.":valid==0?"Choose a supported DX12 game.":n==0?"No pending changes":n==1?"1 pending change":"2 pending changes";
 }
 void Commit(bool reset){
  Game g=Selected;if(g==null)return;
  int[] choice=reset?new[]{4,5}:Desired();
  string details=String.Join("\n",Enumerable.Range(0,2).Where(i=>choice[i]!=current[i]).Select(i=>(i==0?"Upscaling":"Frame generation")+"    "+Provider.Labels[current[i]]+" → "+Provider.Labels[choice[i]]));
  if(String.IsNullOrEmpty(details))return;
  string warning=g.Witcher?"":"This game has not been tested. Use only offline without anti-cheat.\n\n";
  if(MessageBox.Show(w,warning+g+"\n"+g.Dir+"\n\n"+details+"\n\nKeep verified AMD backups for future restores.",reset?"Restore original AMD versions?":"Apply selected versions?",MessageBoxButton.YesNo,MessageBoxImage.Question,MessageBoxResult.No)!=MessageBoxResult.Yes)return;
  try{Provider.Apply(g,current,choice);Scan();summary.Text=reset?"AMD originals restored":"Changes verified. Ready to play.";}
  catch(Exception e){Scan();MessageBox.Show(w,e.Message,"Could not complete the switch",MessageBoxButton.OK,MessageBoxImage.Warning);}
 }
#if TESTBUILD
 static void Test(){
  var found=new System.Collections.Generic.List<Game>();
  Console.WriteLine("Games: "+String.Join(", ",found));
  var live=new Game(Path.Combine(Path.GetFullPath("../compat/normal"),"fixture415.exe"));
  Provider.Check(Compatibility.Api(Path.Combine(live.Dir,Provider.Loader))&&Compatibility.Api(Provider.Target(live,0))&&Compatibility.Api(Provider.Target(live,1))&&!Compatibility.Api(live.Exe),"Export detection");
  Console.WriteLine(Compatibility.Detect(live));Console.WriteLine(Compatibility.PathFor(live));
  var ui=new Center();ui.Pick(live);ui.Scan();
  // The fixture holds Adaptive 4.15 and NaviFrame 2.20: both are recognised and kept until another choice is made.
  Provider.Check(ui.current[0]==15&&ui.current[1]==16&&ui.restore.IsEnabled&&!ui.apply.IsEnabled&&ui.Desired().SequenceEqual(new[]{15,16}),"Default buttons");
  Provider.Check(ui.menus[0].Items.Count==3&&(string)ui.menus[0].Items[1]=="Adaptive 4.17"&&ui.menus[1].Items.Count==3&&(string)ui.menus[1].Items[1]=="NaviFrame 1.0","Menus");
  ui.menus[1].SelectedIndex=1;Provider.Check(ui.apply.IsEnabled&&ui.Desired().SequenceEqual(new[]{15,18}),"Upgrade to NaviFrame 1.0, keep Adaptive");
  var root=(FrameworkElement)ui.w.Content;
  root.Measure(new Size(808,625));root.Arrange(new Rect(0,0,808,625));root.UpdateLayout();
  var bmp=new RenderTargetBitmap(808,625,96,96,PixelFormats.Pbgra32);
  var visual=new DrawingVisual();
  using(var dc=visual.RenderOpen()){dc.DrawRectangle(ui.w.Background,null,new Rect(0,0,808,625));}
  bmp.Render(visual);bmp.Render(root);
  var ico=new PngBitmapEncoder();ico.Frames.Add(BitmapFrame.Create(Brand()));using(var mem=new MemoryStream()){
   ico.Save(mem);using(var writer=new BinaryWriter(File.Create("Brand.ico"))){
    writer.Write(new byte[]{0,0,1,0,1,0,64,64,0,0,1,0,32,0});writer.Write((int)mem.Length);writer.Write(22);writer.Write(mem.ToArray());
   }
  }
  var enc=new PngBitmapEncoder();enc.Frames.Add(BitmapFrame.Create(bmp));using(var s=File.Create("preview.png"))enc.Save(s);
  ui.menus[0].SelectedIndex=2;ui.menus[1].SelectedIndex=2;Provider.Check(ui.Desired().SequenceEqual(new[]{4,5}),"Both AMD");
  ui.menus[1].SelectedIndex=1;Provider.Check(ui.Desired().SequenceEqual(new[]{4,18}),"AMD upscaling, NaviFrame 1.0");
  ui.menus[0].SelectedIndex=1;Provider.Check(ui.Desired().SequenceEqual(new[]{19,18}),"Adaptive 4.17, NaviFrame 1.0");
  string dir=Directory.CreateDirectory("demo-"+Guid.NewGuid().ToString("N")).FullName;
  var game=new Game(Path.Combine(dir,"sample.exe"));File.WriteAllText(game.Exe,"fixture");
  File.Copy(Path.Combine(live.Dir,Provider.Loader),Path.Combine(dir,Provider.Loader));
  for(int i=0;i<2;i++)File.Copy(Provider.Backup(live,i),Provider.Target(game,i));
  string ini=Path.Combine(dir,"test.ini");
  var check=new CheckBox{IsChecked=true};
  Compatibility.Save(ini,new[]{"OriginalSR"},new[]{check});
  Provider.Check(File.ReadAllText(ini).Contains("OriginalSR=1"),"profile creation");
  check.IsChecked=false;Compatibility.Save(ini,new[]{"OriginalSR"},new[]{check});
  Provider.Check(File.ReadAllText(ini).Contains("OriginalSR=0"),"profile replacement");File.Delete(ini);
  int pid=Process.GetCurrentProcess().Id;
  foreach(string channel in new[]{"sr","fg"}){
   using(var map=System.IO.MemoryMappedFiles.MemoryMappedFile.CreateNew(@"Local\NaviDirect."+pid+"."+channel,512))
   using(var view=map.CreateViewAccessor()){
    byte[] data=System.Text.Encoding.ASCII.GetBytes("test status");
    view.Write(0,1);view.WriteArray(4,data,0,data.Length);
    Provider.Check(Compatibility.Read(pid,channel)=="Waiting","ignore torn status");
    view.Write(0,2);Provider.Check(Compatibility.Read(pid,channel)=="test status","read status");
   }
  }
  Console.WriteLine("PASS profile save and replace, both live channels");
  int[] states={4,5};
  foreach(var next in new[]{new[]{4,18},new[]{19,18},new[]{19,5},new[]{4,5},new[]{19,18},new[]{4,18}}){
   Provider.Apply(game,states,next);
   for(int i=0;i<2;i++)Provider.Check(Provider.Inspect(game,i)==next[i],"Mismatch");
   states=next;
  }
  // Older builds in the game are recognised, can be kept or replaced, and are never installed.
  for(int i=0;i<2;i++)File.Copy(Provider.Backup(live,i),Provider.Backup(game,i),true);  // an older install left AMD backups behind
  File.Copy(Path.Combine("res","v17.dll"),Provider.Target(game,1),true);File.Copy(Path.Combine("res","v15.dll"),Provider.Target(game,0),true);
  states=new[]{15,17};for(int i=0;i<2;i++)Provider.Check(Provider.Inspect(game,i)==states[i],"Older build not recognised");
  foreach(var bad in new[]{new[]{14,17},new[]{15,16}}){bool refused=false;try{Provider.Apply(game,states,bad);}catch(IOException){refused=true;}Provider.Check(refused,"Older build installed");}
  Provider.Apply(game,states,new[]{15,18});states=new[]{15,18};
  for(int i=0;i<2;i++)Provider.Check(Provider.Inspect(game,i)==states[i],"Keep Adaptive, upgrade NaviFrame");
  Provider.Apply(game,states,new[]{19,18});states=new[]{19,18};
  Provider.Check(Provider.Inspect(game,0)==19,"Upgrade Adaptive 4.15 to 4.17");
  Provider.Apply(game,states,new[]{4,18});states=new[]{4,18};
  Provider.Check(Provider.Inspect(game,0)==4,"Replace Adaptive with AMD");
  using(var locked=File.Open(Provider.Target(game,1),FileMode.Open,FileAccess.Read,FileShare.Read)){
   bool rejected=false;try{Provider.Apply(game,states,new[]{4,5});}catch(IOException){rejected=true;}
   Provider.Check(rejected&&Provider.Inspect(game,1)==18,"Rollback");
  }
  File.WriteAllText(Provider.Backup(game,0),"bad");
  File.WriteAllText(Provider.Target(game,1),"unknown");
  for(int i=0;i<2;i++){
   bool rejected=false;try{Provider.Inspect(game,i);}catch(IOException){rejected=true;}
   Provider.Check(rejected,"Unknown or corrupt file accepted");
   File.Delete(Provider.Target(game,i));File.Delete(Provider.Backup(game,i));
  }
  File.Delete(game.Exe);File.Delete(Path.Combine(dir,Provider.Loader));Directory.Delete(dir);
  Console.WriteLine("PASS detection, selections, backup, original restore, rollback and corruption handling");
 }
#endif
 [STAThread]public static void Main(string[] args){
  try{
#if TESTBUILD
   if(args.Length==1&&args[0]=="--self-test"){Test();return;}
#endif
   new Application().Run(new Center().w);
  }catch(Exception e){if(args.Length>0){Console.WriteLine(e);Environment.ExitCode=1;}else MessageBox.Show(e.Message,"NaviDirect");}
 }
}


