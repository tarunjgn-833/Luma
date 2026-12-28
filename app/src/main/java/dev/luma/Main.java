package dev.luma;
import android.app.Activity;
import android.content.*;
import android.graphics.*;
import android.hardware.camera2.*;
import android.os.*;
import android.widget.*;
import android.view.View;
import java.util.*;
import java.io.*;
import java.util.concurrent.*;

public class Main extends Activity {
    static { System.loadLibrary("photo"); }
    private static native boolean grade(Bitmap image,String look);
    final ExecutorService jobs=Executors.newSingleThreadExecutor();
    ImageView view;
    TextView status;
    Bitmap original,edited;
    Button pick,compare,save;
    boolean before;
    Button button(LinearLayout box,String name,View.OnClickListener action){
        Button b=new Button(this);
        b.setText(name); b.setOnClickListener(action); box.addView(b); return b;
    }
    public void onCreate(Bundle state){
        super.onCreate(state);
        LinearLayout box=new LinearLayout(this);
        box.setOrientation(LinearLayout.VERTICAL);
        box.setPadding(28,32,28,32);
        status=new TextView(this);
        status.setText("LUMA  /  SDR photo lab     •     2048 px max");
        box.addView(status);
        view=new ImageView(this);
        box.addView(view,new LinearLayout.LayoutParams(-1,0,1));
        pick=button(box,"Open photo",v->startActivityForResult(
            new Intent(Intent.ACTION_OPEN_DOCUMENT).addCategory(Intent.CATEGORY_OPENABLE).setType("image/*"),1));
        compare=button(box,"Show original",v->{
            before=!before;
            view.setImageBitmap(before?original:edited);
            compare.setText(before?"Show grade":"Show original");
        });
        save=button(box,"Save graded PNG",v->startActivityForResult(
            new Intent(Intent.ACTION_CREATE_DOCUMENT).setType("image/png")
            .putExtra(Intent.EXTRA_TITLE,"Luma.png"),2));
        button(box,"Inspect cameras",v->{
            if(checkSelfPermission(android.Manifest.permission.CAMERA)==0) probe();
            else requestPermissions(new String[]{android.Manifest.permission.CAMERA},3);
        });
        compare.setEnabled(false); save.setEnabled(false);
        setContentView(box);
    }
    public void onRequestPermissionsResult(int code,String[] names,int[] results){
        super.onRequestPermissionsResult(code,names,results);
        if(code==3 && results.length>0 && results[0]==0) probe();
    }
    void probe(){
        StringBuilder r=new StringBuilder(Build.MANUFACTURER+" "+Build.MODEL+" API "+Build.VERSION.SDK_INT+"\n");
        try{
            CameraManager manager=getSystemService(CameraManager.class);
            for(String id:manager.getCameraIdList()){
                CameraCharacteristics c=manager.getCameraCharacteristics(id);
                r.append("\nID "+id+" facing "+c.get(CameraCharacteristics.LENS_FACING)
                    +"\nFocal mm "+Arrays.toString(c.get(CameraCharacteristics.LENS_INFO_AVAILABLE_FOCAL_LENGTHS))
                    +"\nAE fps "+Arrays.toString(c.get(CameraCharacteristics.CONTROL_AE_AVAILABLE_TARGET_FPS_RANGES))+"\n");
                if(Build.VERSION.SDK_INT>=33){
                    var profiles=c.get(CameraCharacteristics.REQUEST_AVAILABLE_DYNAMIC_RANGE_PROFILES);
                    if(profiles!=null) r.append("HLG10 "+profiles.getSupportedProfiles().contains(
                        android.hardware.camera2.params.DynamicRangeProfiles.HLG10)+"\n");
                }
                var map=c.get(CameraCharacteristics.SCALER_STREAM_CONFIGURATION_MAP);
                if(map==null) continue;
                for(int fmt:new int[]{ImageFormat.PRIVATE,ImageFormat.YUV_420_888}){
                    var sizes=map.getOutputSizes(fmt);
                    if(sizes==null) continue;
                    for(var s:sizes) if(s.getWidth()>=1280 && s.getWidth()*9==s.getHeight()*16)
                        r.append((fmt==ImageFormat.PRIVATE?"Private ":"YUV ")+s+" min ns "+
                            map.getOutputMinFrameDuration(fmt,s)+"\n");
                }
            }
        }catch(Exception e){r.append(e.toString());}
        new android.app.AlertDialog.Builder(this).setTitle("Advertised modes only").setMessage(r.toString())
            .setPositiveButton("Close",null).setNeutralButton("Copy",(d,i)->getSystemService(ClipboardManager.class)
            .setPrimaryClip(ClipData.newPlainText("Camera report",r.toString()))).show();
    }
    void ready(String message){
        status.setText(message);
        pick.setEnabled(true); compare.setEnabled(edited!=null); save.setEnabled(edited!=null);
    }
    protected void onActivityResult(int code,int result,Intent data){
        super.onActivityResult(code,result,data);
        if(result!=RESULT_OK || data==null || data.getData()==null) return;
        pick.setEnabled(false); compare.setEnabled(false); save.setEnabled(false);
        status.setText("Working…");
        jobs.execute(()->{
            try{
                if(code==2){
                    try(OutputStream out=getContentResolver().openOutputStream(data.getData(),"wt")){
                        if(edited==null || !edited.compress(Bitmap.CompressFormat.PNG,100,out)) throw new IOException();
                    }
                    runOnUiThread(()->ready("Saved graded PNG"));
                    return;
                }
                Bitmap src=ImageDecoder.decodeBitmap(ImageDecoder.createSource(getContentResolver(),data.getData()),(decoder,info,s)->{
                    decoder.setAllocator(ImageDecoder.ALLOCATOR_SOFTWARE);
                    decoder.setTargetColorSpace(ColorSpace.get(ColorSpace.Named.SRGB));
                    int w=info.getSize().getWidth(),h=info.getSize().getHeight();
                    double scale=Math.min(1.,2048./Math.max(w,h));
                    decoder.setTargetSize(Math.max(1,(int)Math.round(w*scale)),Math.max(1,(int)Math.round(h*scale)));
                });
                Bitmap a=Bitmap.createBitmap(src.getWidth(),src.getHeight(),Bitmap.Config.ARGB_8888);
                a.eraseColor(Color.WHITE);
                new Canvas(a).drawBitmap(src,0,0,null);
                Bitmap b=a.copy(Bitmap.Config.ARGB_8888,true);
                try(BufferedReader in=new BufferedReader(new InputStreamReader(getAssets().open("soft.look")))){
                    if(!grade(b,in.readLine())) throw new IOException("Grade failed");
                }
                runOnUiThread(()->{
                    original=a; edited=b; before=false;
                    compare.setText("Show original"); view.setImageBitmap(b);
                    ready("Soft  /  "+a.getWidth()+" × "+a.getHeight());
                });
            }catch(Exception e){runOnUiThread(()->ready("Failed • "+e.getMessage()));}
        });
    }
    protected void onDestroy(){jobs.shutdown();super.onDestroy();}
}
