using System;
using System.IO;
using System.Text;
using System.Collections.Generic;
using System.Runtime.InteropServices;
using System.Security.Cryptography;
using System.Text.RegularExpressions;
using System.Windows.Forms;
using System.Threading.Tasks;
using Clip=Windows.ApplicationModel.DataTransfer.Clipboard;
class ImageRestore:NativeWindow {
 const string U="user32.dll", K="kernel32.dll";
 [DllImport(U)] static extern bool AddClipboardFormatListener(IntPtr w);
#if TEST
 static Dictionary<uint,byte[]> mock=new Dictionary<uint,byte[]>();
 static bool OpenClipboard(IntPtr w){return true;}
 static bool CloseClipboard(){return true;}
 static bool EmptyClipboard(){mock.Clear();return true;}
 static uint GetClipboardSequenceNumber(){return 1;}
 static bool IsClipboardFormatAvailable(uint f){return mock.ContainsKey(f);}
#else
 [DllImport(U)] static extern bool OpenClipboard(IntPtr w);
 [DllImport(U)] static extern bool CloseClipboard();
 [DllImport(U)] static extern bool EmptyClipboard();

 [DllImport(U)] static extern uint GetClipboardSequenceNumber();
 [DllImport(U)] static extern IntPtr GetClipboardData(uint f);
 [DllImport(U)] static extern IntPtr SetClipboardData(uint f,IntPtr h);
 [DllImport(U)] static extern bool IsClipboardFormatAvailable(uint f);
#endif
 [DllImport(U)] static extern uint RegisterClipboardFormat(string name);
 [DllImport(K)] static extern IntPtr GlobalAlloc(uint flags,int n);
 [DllImport(K)] static extern IntPtr GlobalFree(IntPtr h);
 [DllImport(K)] static extern IntPtr GlobalLock(IntPtr h);
 [DllImport(K)] static extern bool GlobalUnlock(IntPtr h);
 [DllImport(K)] static extern UIntPtr GlobalSize(IntPtr h);
 static uint html,gif,png;
 static string root=Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.LocalApplicationData),"NativeClipboard256","Images");
 static void Init(){html=RegisterClipboardFormat("HTML Format");gif=RegisterClipboardFormat("GIF");png=RegisterClipboardFormat("PNG");}
#if TEST
 static byte[] Read(uint fmt){return mock[fmt];}
 static bool Put(uint fmt,byte[] b){mock[fmt]=b;return true;}
#else
 static byte[] Read(uint fmt){
 var h=GetClipboardData(fmt);if(h==IntPtr.Zero)return null;
 long n=(long)GlobalSize(h).ToUInt64();if(n<1||n>8388608)return null;
 var p=GlobalLock(h);if(p==IntPtr.Zero)return null;
 try{var bytes=new byte[n];Marshal.Copy(p,bytes,0,(int)n);return bytes;}finally{GlobalUnlock(h);}
 }
 static bool Put(uint fmt,byte[] bytes){
 var h=GlobalAlloc(0x42,bytes.Length);if(h==IntPtr.Zero)return false;
 var p=GlobalLock(h);if(p!=IntPtr.Zero){Marshal.Copy(bytes,0,p,bytes.Length);GlobalUnlock(h);
 if(SetClipboardData(fmt,h)!=IntPtr.Zero)return true;}GlobalFree(h);return false;
 }
#endif
 static string Source(string data,bool resource=false){
 var matches=Regex.Matches(data,@"(?i)<img\b[^>]*?\s+src\s*=\s*[""']([^""']+)[""']");
 if(matches.Count!=1)return null;
 Uri u;if(!Uri.TryCreate(System.Net.WebUtility.HtmlDecode(matches[0].Groups[1].Value),UriKind.Absolute,out u)||!u.IsFile||u.IsUnc)return null;
 string path=Path.GetFullPath(u.LocalPath);
 if(resource){
 string prefix=Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.LocalApplicationData),@"Microsoft\Windows\Clipboard\HistoryData\");
 if(!path.StartsWith(prefix,StringComparison.OrdinalIgnoreCase))return null;
 string[] parts=path.Substring(prefix.Length).Split('\\');Guid g;
 return parts.Length==4&&parts[2]=="ResourceMap"&&Guid.TryParseExact(parts[0],"B",out g)&&Guid.TryParseExact(parts[1],"B",out g)&&Guid.TryParseExact(parts[3],"B",out g)?path:null;
 }
 return Regex.IsMatch(path,@"(?i)^[A-Z]:\\QQ\\Tencent Files\\[0-9]+\\nt_qq\\nt_data\\(?:Emoji\\emoji-recv|Pic)\\\d{4}-\d\d\\Ori\\(?:[a-f0-9]{32}|[a-f0-9]{8}(?:-[a-f0-9]{4}){3}-[a-f0-9]{12})\.(gif|png)$")?path:null;
 }
 static string Key(string path){using(var hash=SHA256.Create())return BitConverter.ToString(hash.ComputeHash(Encoding.UTF8.GetBytes(path.ToUpperInvariant()))).Replace("-","");}
 static bool Valid(byte[] b,bool anim){return b.Length>12&&(anim?(Encoding.ASCII.GetString(b,0,6)=="GIF89a"||Encoding.ASCII.GetString(b,0,6)=="GIF87a"):BitConverter.ToUInt64(b,0)==0x0a1a0a0d474e5089UL);}
 static byte[] Load(string path,string key){
 string f=Path.Combine(root,key+".bin");bool anim=path.EndsWith(".gif",StringComparison.OrdinalIgnoreCase);
 if(File.Exists(f)){var b=ProtectedData.Unprotect(File.ReadAllBytes(f),null,DataProtectionScope.CurrentUser);return Valid(b,anim)?b:null;}
 var info=new FileInfo(path);if(!info.Exists||info.Length>4194304)return null;
 var data=File.ReadAllBytes(path);if(!Valid(data,anim))return null;
 var enc=ProtectedData.Protect(data,null,DataProtectionScope.CurrentUser);
 File.WriteAllBytes(f+".tmp",enc);File.Move(f+".tmp",f);return data;
 }
 static bool AddImage(string path,byte[] data){
 bool anim=path.EndsWith(".gif",StringComparison.OrdinalIgnoreCase);
 uint fmt=anim?gif:png;
 if(!IsClipboardFormatAvailable(fmt))Put(fmt,data);
 uint mime=RegisterClipboardFormat(anim?"image/gif":"image/png");if(!IsClipboardFormatAvailable(mime))Put(mime,data);
 if(!IsClipboardFormatAvailable(RegisterClipboardFormat("Preferred DropEffect")))Put(RegisterClipboardFormat("Preferred DropEffect"),BitConverter.GetBytes(1));
 return Drop(path);}
 static bool Drop(string path){if(!IsClipboardFormatAvailable(15)){
 byte[] name=Encoding.Unicode.GetBytes(path+"\0\0");var drop=new byte[20+name.Length];drop[0]=20;drop[16]=1;Buffer.BlockCopy(name,0,drop,20,name.Length);
 return Put(15,drop);}
 return true;
 }

 static readonly Dictionary<string,string> paths=new Dictionary<string,string>(StringComparer.OrdinalIgnoreCase);
 bool busy,again;
 int errors;
 async void Sync(){
 if(busy){again=true;return;}busy=true;
 try{do{
 again=false;
 var result=await Clip.GetHistoryItemsAsync();
 if(result.Status.ToString()!="Success")return;
 var live=new HashSet<string>();var ids=new HashSet<string>();bool complete=true;
 foreach(var item in result.Items){
 ids.Add(item.Id);
 try{string path;
 if(!paths.TryGetValue(item.Id,out path)){
 var v=item.Content;
 if(v.Contains("Bitmap")&&v.Contains("HTML Format"))path=Source(await v.GetHtmlFormatAsync());
 paths[item.Id]=path;}
 if(path==null)continue;
 string key=Key(path);
 if(live.Add(key)&&!File.Exists(Path.Combine(root,key+".bin")))await Task.Run(()=>Load(path,key));
 }catch{errors++;complete=false;}
 }
 foreach(var id in new List<string>(paths.Keys))if(!ids.Contains(id))paths.Remove(id);
 if(complete&&!again)foreach(var f in Directory.GetFiles(root,"*.bin")){
 string k=Path.GetFileNameWithoutExtension(f);if(Regex.IsMatch(k,"^[A-F0-9]{64}$")&&!live.Contains(k))File.Delete(f);}
 File.WriteAllText(Path.Combine(root,"status.txt"),"items="+ids.Count+" sources="+live.Count+" errors="+errors);
 }while(again);}catch{errors++;}finally{busy=false;}
 }
 static string temp;
 static void Cleanup(){if(temp!=null){try{File.Delete(temp);temp=null;}catch{}}}
 static uint own;
 static void Changed(IntPtr window){
 var watch=System.Diagnostics.Stopwatch.StartNew();
 if(own==GetClipboardSequenceNumber()||!OpenClipboard(window))return;
 byte[] originalHtml=null;string path=null,res=null;uint seq;string mode="source";
 try{
 Cleanup();
 if(IsClipboardFormatAvailable(15))return;
 if(!IsClipboardFormatAvailable(RegisterClipboardFormat("ClipboardHistoryItemId")))return;
 if(!IsClipboardFormatAvailable(html)||(!IsClipboardFormatAvailable(8)&&!IsClipboardFormatAvailable(17)&&!IsClipboardFormatAvailable(2)))return;
 var raw=Read(html);if(raw==null)return;originalHtml=raw;string content=Encoding.UTF8.GetString(raw);
 uint idfmt=RegisterClipboardFormat("ClipboardHistoryItemId");
 if(IsClipboardFormatAvailable(idfmt)){
 var id=Read(idfmt);
 if(id!=null)paths.TryGetValue(Encoding.Unicode.GetString(id).TrimEnd((char)0),out path);
 res=Source(content,true);
 mode=path!=null?"id":"resource";
 }
 if(path==null&&res==null)path=Source(content);seq=GetClipboardSequenceNumber();
 }finally{CloseClipboard();}
 byte[] data=null;
 if(path!=null&&File.Exists(path)&&new FileInfo(path).Length<=4194304){data=File.ReadAllBytes(path);if(!Valid(data,path.EndsWith(".gif",StringComparison.OrdinalIgnoreCase)))data=null;}
 if(data==null&&path!=null&&File.Exists(Path.Combine(root,Key(path)+".bin")))data=Load(path,Key(path));
 if(data==null&&res!=null&&File.Exists(res)&&new FileInfo(res).Length<=4194304){
 data=File.ReadAllBytes(res);
 if(!Valid(data,true)&&!Valid(data,false))return;
 path=null;mode="resource";
 }
 if(data==null){if(res!=null||mode!="source")Log("unmatched");return;}
 if(path==null||!File.Exists(path)){
 temp=Path.Combine(root,Guid.NewGuid().ToString("N")+(Valid(data,true)?".gif":".png"));File.WriteAllBytes(temp,data);path=temp;}
 if(!OpenClipboard(window))return;
 try{if(seq!=GetClipboardSequenceNumber()||IsClipboardFormatAvailable(15))return;
 if(!EmptyClipboard())return;
 Put(RegisterClipboardFormat("ExcludeClipboardContentFromMonitorProcessing"),new byte[4]);
 Put(RegisterClipboardFormat("CanIncludeInClipboardHistory"),new byte[4]);
 Drop(path);
 AddImage(path,data);
 Put(html,originalHtml);
 own=GetClipboardSequenceNumber();
 }finally{CloseClipboard();}
 Log(mode+" ms="+watch.ElapsedMilliseconds+" file="+IsClipboardFormatAvailable(15)+" format="+IsClipboardFormatAvailable(path.EndsWith(".gif",StringComparison.OrdinalIgnoreCase)?gif:png));
 }
 static void Log(string value){File.WriteAllText(Path.Combine(root,"last.txt"),DateTime.Now.ToString("s")+" "+value);}
 protected override void WndProc(ref Message msg){
 if(msg.Msg==0x31d)try{Changed(Handle);}catch(Exception ex){errors++;Log(ex.GetType().Name);}
 base.WndProc(ref msg);}
 void Start(){
 Directory.CreateDirectory(root);
 SynchronizationContextSetup();
 CreateHandle(new CreateParams{Parent=new IntPtr(-3)});
 if(!AddClipboardFormatListener(Handle))throw new Exception();
 Clip.HistoryChanged+=(s,e)=>context.Post(x=>Sync(),null);
 Sync();
 Application.Run();}
 System.Threading.SynchronizationContext context;
 void SynchronizationContextSetup(){context=new WindowsFormsSynchronizationContext();System.Threading.SynchronizationContext.SetSynchronizationContext(context);}
#if TEST
 static int Test(string sample){
 root=Path.Combine(Path.GetTempPath(),Guid.NewGuid().ToString("N"));Directory.CreateDirectory(root);
 Init();
 string ext=Path.GetExtension(sample);
 string path=@"C:\QQ\Tencent Files\12345\nt_qq\nt_data\Emoji\emoji-recv\2026-12\Ori\"+Guid.NewGuid().ToString("N")+ext;
 var orig=File.ReadAllBytes(sample);
 var h=Encoding.UTF8.GetBytes("<img src=\""+new Uri(path).AbsoluteUri+"\">\0");
 try{
 Load(sample,Key(path));
 Put(html,h);Put(8,new byte[40]);Changed(IntPtr.Zero);
 if(temp!=null||!IsClipboardFormatAvailable(8))return 5;
 Put(RegisterClipboardFormat("ClipboardHistoryItemId"),new byte[76]);Changed(IntPtr.Zero);
 if(temp==null||!File.Exists(temp)||!IsClipboardFormatAvailable(15))return 2;
 if(!System.Linq.Enumerable.SequenceEqual(orig,File.ReadAllBytes(temp))||
 !System.Linq.Enumerable.SequenceEqual(orig,Read(ext==".gif"?gif:png))||
 !System.Linq.Enumerable.SequenceEqual(h,Read(html))||IsClipboardFormatAvailable(8))return 3;
 Cleanup();return temp==null?0:4;
 }finally{Directory.Delete(root,true);}
 }
#endif
 [STAThread]static int Main(string[] args){
#if TEST
 return Test(args[0]);
#else
 bool first;using(var guard=new System.Threading.Mutex(true,@"Local\NativeClipboard256.ImageRestore",out first)){
 if(!first)return 0;Init();new ImageRestore().Start();GC.KeepAlive(guard);}return 0;
#endif
 }
}
