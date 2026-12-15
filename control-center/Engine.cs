using System;
using System.IO;
using System.Linq;
using System.Collections.Generic;
using System.Security.Cryptography;
using System.Reflection;
using System.Diagnostics;
using System.Text.RegularExpressions;
using Microsoft.Win32;
class Game {
 public string Exe,Name;
 public string Dir{get{return Path.GetDirectoryName(Exe);}}
 public bool Witcher{get{return Path.GetFileName(Exe).Equals("witcher3.exe",StringComparison.OrdinalIgnoreCase);}}
 public override string ToString(){return Witcher?"The Witcher 3":Name;}
 public Game(string exe,string name=null){Exe=Path.GetFullPath(exe);Name=name??Path.GetFileNameWithoutExtension(exe);}
 public bool Running(){
  foreach(var p in Process.GetProcessesByName(Path.GetFileNameWithoutExtension(Exe)))using(p){if(!p.HasExited)return true;}
  return false;
 }
 static string Field(string data,string key){
  return Regex.Match(data,"(?im)^\\s*\""+key+"\"\\s*\"([^\"]+)\"").Groups[1].Value.Replace(@"\\",@"\");
 }
 static void Search(string root,string title,List<Game> found,int depth,ref int budget){
  if(--budget<0 || depth>5)return;
  try{
   if((File.GetAttributes(root)&FileAttributes.ReparsePoint)!=0)return;
   if(File.Exists(Path.Combine(root,"amd_fidelityfx_dx12.dll")) || (File.Exists(Path.Combine(root,Provider.Loader)) && Provider.Files.Any(f=>File.Exists(Path.Combine(root,f))))){
    var exes=Directory.GetFiles(root,"*.exe").Where(e=>!Regex.IsMatch(Path.GetFileName(e),"crash|unins|setup|redist|launcher|anticheat",RegexOptions.IgnoreCase)).ToArray();
    if(exes.Length==1)found.Add(new Game(exes[0],title));
    else foreach(var e in exes)if(Path.GetFileName(e).Equals("witcher3.exe",StringComparison.OrdinalIgnoreCase))found.Add(new Game(e,title));
   }
   foreach(string sub in Directory.EnumerateDirectories(root)){
    if(budget<1)break;
    if(!Regex.IsMatch(Path.GetFileName(sub),"^(content|data|movies|audio|textures|depot|_commonredist)$",RegexOptions.IgnoreCase))Search(sub,title,found,depth+1,ref budget);
   }
  }catch(IOException){}catch(UnauthorizedAccessException){}
 }
 public static List<Game> Find(){
  var result=new List<Game>();
  var libs=new HashSet<string>(StringComparer.OrdinalIgnoreCase);
  libs.Add(Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.ProgramFilesX86),"Steam"));
  var steam=Registry.GetValue(@"HKEY_CURRENT_USER\Software\Valve\Steam","SteamPath",null) as string;
  if(!String.IsNullOrEmpty(steam))libs.Add(steam.Replace('/',Path.DirectorySeparatorChar));
  foreach(string dir in libs.ToArray())try{
   foreach(string l in File.ReadLines(Path.Combine(dir,@"steamapps\libraryfolders.vdf"))){
    string path=Field(l,"path");if(Regex.IsMatch(path,@"^[a-zA-Z]:\\"))libs.Add(path);
   }
  }catch(IOException){}catch(UnauthorizedAccessException){}
  foreach(string lib in libs)try{
   string apps=Path.Combine(lib,"steamapps");
   foreach(string manifest in Directory.GetFiles(apps,"appmanifest_*.acf"))try{
    string data=File.ReadAllText(manifest),sub=Field(data,"installdir");
    if(sub.Length==0||sub.Contains("..")||sub.IndexOfAny(Path.GetInvalidFileNameChars())>=0)continue;
    int budget=300;Search(Path.Combine(apps,"common",sub),Field(data,"name"),result,0,ref budget);
   }catch(IOException){}catch(UnauthorizedAccessException){}
  }catch(IOException){}catch(UnauthorizedAccessException){}
  return result.GroupBy(g=>g.Exe,StringComparer.OrdinalIgnoreCase).Select(g=>g.First()).OrderByDescending(g=>g.Witcher).ToList();
 }
}
static class Provider {
 public static readonly string[] Files={"amd_fidelityfx_upscaler_dx12.dll","amd_fidelityfx_framegeneration_dx12.dll"};
 public static readonly string[] Labels={"Adaptive 4.9","Adaptive 4.10","NaviFrame 2.13","NaviFrame 2.14","AMD original","AMD original","Adaptive 4.11","NaviFrame 2.15","Adaptive 4.12","NaviFrame 2.16","NaviFrame 2.17","NaviFrame 2.18","NaviFrame 2.19","Adaptive 4.13","Adaptive 4.14","Adaptive 4.15","NaviFrame 2.20","NaviFrame 2.21d","NaviFrame 1.0","Adaptive 4.17"};
 public static readonly string[] Hashes={
 "CF06B40BAC8481541C620CE1A196A12516CAA7F66525CF6343737C8CF0E32BAE",
 "31E972717FCBE446E1B8FDFE20DE71C6F16482EC2F2FE5FBFE3B7BB8ACD31FC0",
 "86D03F2E2B002C847B502BF3A4CFC9127B5F3503B2305E27B43DE62DCCBBAC5F",
 "117E7A52467154FE19805B7C368AE0243A66CCCF4EB3571A253BBC4787484A69","D0DCCCC74A43C44BA435B7A369B456E0970D8A4464E4BD683119B374F2C9FB46","02297BEEDD285E822D3A64F314CF00FAF378DCEC0EDC47FF0C4DD71B3A8C2F18","FF2D990C719FBB9E1161AA7CAB5E3F6334E1DF379B77B253CF1CF21D3D58B672","58EE0EAD34456D7553C1DF6EBA68E166C7A9BAD3EA2050D8A7B460F447168134","5F747D42734740700C658ADAD38405FAB767F92E62A3C81E66A64B3D9C990614","44F1842D44C057AF4ABCFBCE811BC9E454CE4011621D7F18FE4DAD6A20D1DF33","CCF5F724672FEB135E38C5ACB9F6ED96E25FD1AA86128AB067F2490C29319EAD","C846DAA631D992AF926BC2A5E1819D8A52A10176A0FF5466103A5E411F37E97D","9961DB608D1938FE2D8F696C281E14685DC2A2430F7ED0CECDDC9652E394CF90","E4513F82EE0064633A22B3EB646FFBE988C061885C2EFE551E2DD2AEAC2C01CC","AF782A1395EBCA6E10D83770B3044B96C55800124B5A6F1A4251DD6F96A75C68","8FD23585E61FD6A6FBBD5F38C5E3D26846244BBE1339EEB9EC36DEF868E360F7","00BC2D1AF6FF250BCD298156F968267498468D2C7FE68311EB29FCA9400A02B6","A78EA8BCB1B64640F1C3E943AD3B5DA977BEDF045FBEBC68D9E425188D18B746","87AAEA343928B6B5C63116D9D5AB4AAEC81AC6F5A51910F9B6731952DA5C40FA","91CC032EE45D51CFE13229F1DE30E32368B8366CA407459DF40DC0053248F935"};

 // NaviDirect 1.0 ships NaviFrame 1.0 (18) and AMD's originals (4+i); the upscaler is AMD original only.
 // Older builds are still recognised when installed: they can be kept or replaced, but never installed.
 public static readonly int[][] Offers={new[]{19,4},new[]{18,5}};
 static readonly int[][] Older={new[]{0,1,6,8,13,14,15},new[]{2,3,7,9,10,11,12,16,17}};
 public static bool Offered(int i,int k){return Array.IndexOf(Offers[i],k)>=0;}
 public static bool Known(int i,int k){return Offered(i,k)||Array.IndexOf(Older[i],k)>=0;}
 public const string Loader="amd_fidelityfx_loader_dx12.dll";
 const string loaderHash="E2D85AA05A9BD9ED8B38935FDF5199372CCA6F74C12015143BB6F945EE1608AA";
 public static string Hash(string file){
  if(!File.Exists(file))return "";
  Check((File.GetAttributes(file)&FileAttributes.ReparsePoint)==0,"Linked DLLs are unsupported.");
  using(var s=File.OpenRead(file))using(var h=SHA256.Create())return BitConverter.ToString(h.ComputeHash(s)).Replace("-","");
 }
 public static void Check(bool pass,string msg){if(!pass)throw new IOException(msg);}
 public static string Target(Game g,int i){return Path.Combine(g.Dir,Files[i]);}
 public static string Backup(Game g,int i){return i==0?Target(g,0)+".4.1.1.2740.bak":Path.Combine(g.Dir,"NaviFrame-AMD-original.dll");}
 public static int Inspect(Game g,int i){
  Check(File.Exists(g.Exe)&&g.Exe.EndsWith(".exe",StringComparison.OrdinalIgnoreCase),"Select the game executable.");
  Check(Compatibility.Api(Path.Combine(g.Dir,Loader)),"Missing x64 FidelityFX API");
  Check(Hash(Path.Combine(g.Dir,Loader))==loaderHash,"Missing or unsupported AMD loader");
  string h=Hash(Target(g,i));
  Check(h!="","Provider missing beside this EXE");
  int k=Array.IndexOf(Hashes,h);
  Check(Known(i,k),"Unknown version, changes blocked");
  string backup=Hash(Backup(g,i));
  Check(backup==Hashes[i+4]||(k==4+i&&backup==""),"Original AMD backup missing or altered");
  return k;
 }
 static void Closed(Game g){Check(!g.Running(),"Close the game, then refresh.");}
 public static void Apply(Game g,int[] before,int[] after){
  Closed(g);
  string[] tmp=new string[2],old=new string[2];bool[] done=new bool[2];
  try{
   for(int i=0;i<2;i++){
    if(before[i]==after[i])continue;
    int k=after[i];
    Check(Offered(i,k),"Invalid provider selection.");
    Check(Inspect(g,i)==before[i],"Game files changed. Refresh first.");
    string t=Target(g,i),b=Backup(g,i);
    tmp[i]=t+"."+Guid.NewGuid().ToString("N")+".tmp";old[i]=tmp[i]+".old";
    if(!File.Exists(b)){
     Check(before[i]==4+i,"Missing original.");
     File.Copy(t,tmp[i],false);Check(Hash(tmp[i])==Hashes[4+i],"Backup mismatch.");File.Move(tmp[i],b);
    }
    Check(Hash(b)==Hashes[4+i],"Invalid original backup.");
    if(k==4+i)File.Copy(b,tmp[i],false);
    else using(var src=Assembly.GetExecutingAssembly().GetManifestResourceStream("v"+k))
     using(var dst=new FileStream(tmp[i],FileMode.CreateNew,FileAccess.Write,FileShare.None)){src.CopyTo(dst);dst.Flush(true);}
    Check(Hash(tmp[i])==Hashes[k],"Staged file failed verification.");
   }
   for(int i=0;i<2;i++)if(tmp[i]!=null){
    Closed(g);Check(Inspect(g,i)==before[i],"Game files changed. Refresh first.");
    File.Replace(tmp[i],Target(g,i),old[i]);done[i]=true;
    Check(Hash(old[i])==Hashes[before[i]]&&Inspect(g,i)==after[i],"Verification failed.");
   }
  }catch(Exception e){
   string failed="";
   for(int i=1;i>=0;i--)if(done[i])try{File.Replace(old[i],Target(g,i),null);Check(Hash(Target(g,i))==Hashes[before[i]],"Restore failed");}catch{failed+="\n"+old[i];}
   if(failed!="")throw new IOException("Rollback incomplete. Check the previous files at "+failed,e);
   throw;
  }finally{foreach(string t in tmp)if(t!=null&&File.Exists(t))try{File.Delete(t);}catch(IOException){}}
  foreach(string t in old)if(t!=null&&File.Exists(t))File.Delete(t);
 }
}
