// SPDX-License-Identifier: GPL-3.0-only
package org.openiwengine.mobile;
import android.app.Activity;
import android.os.Bundle;
import android.content.Intent;
import android.database.Cursor;
import android.net.Uri;
import android.provider.OpenableColumns;
import android.widget.Toast;
import java.io.*;
import java.util.Locale;
import java.util.UUID;

public final class ImportActivity extends Activity {
    @Override public void onCreate(Bundle state){
        super.onCreate(state);
        if(state==null){
            Intent picker=new Intent(Intent.ACTION_OPEN_DOCUMENT);
            picker.setType("*/*");picker.addCategory(Intent.CATEGORY_OPENABLE);
            startActivityForResult(picker,42);
        }
    }
    @Override protected void onActivityResult(int request,int result,Intent data){
        super.onActivityResult(request,result,data);
        if(request!=42||result!=RESULT_OK||data==null||data.getData()==null){finish();return;}
        Uri uri=data.getData();
        new Thread(()->{
            String message="Import failed";
            File temporary=null;
            try{
                if(!"content".equals(uri.getScheme()))throw new IOException("Not a document");
                String name=null;
                try(Cursor c=getContentResolver().query(uri,new String[]{OpenableColumns.DISPLAY_NAME},null,null,null)){
                    if(c!=null&&c.moveToFirst())name=c.getString(0);
                }
                if(name==null)throw new IOException("Missing file name");
                String lower=name.toLowerCase(Locale.ROOT);
                String ext=lower.endsWith(".iwd")?".iwd":lower.endsWith(".iwi")?".iwi":lower.endsWith(".ff")?".ff":lower.endsWith(".obj")?".obj":lower.endsWith(".xmodel_export")?".xmodel_export":lower.endsWith(".d3dbsp")?".d3dbsp":lower.endsWith(".oiws")?".oiws":"";
                if(ext.isEmpty())throw new IOException("Choose IWD, IWI, FF, OBJ, XMODEL_EXPORT, D3DBSP or OIWS");
                File dir=new File(getFilesDir(),"game-data/"+(ext.equals(".ff")?"zone":"main"));
                if(!dir.isDirectory()&&!dir.mkdirs())throw new IOException("Cannot create storage");
                String stem=name.substring(0,name.length()-ext.length()).replaceAll("[^A-Za-z0-9._-]","_");
                if(stem.length()>48)stem=stem.substring(0,48);
                if(stem.isEmpty()||stem.startsWith("."))stem="scene";
                File target=new File(dir,stem+"-"+UUID.randomUUID().toString().substring(0,12)+ext);
                temporary=File.createTempFile("import-",".tmp",dir);
                long total=0; byte[] buffer=new byte[65536];
                try(InputStream input=getContentResolver().openInputStream(uri);OutputStream out=new FileOutputStream(temporary)){
                    if(input==null)throw new IOException("Cannot open document");
                    int n;while((n=input.read(buffer))!=-1){total+=n;if(total>512L*1024*1024)throw new IOException("File exceeds 512 MiB");out.write(buffer,0,n);}
                }
                if(total==0||!temporary.renameTo(target))throw new IOException("Cannot commit import");
                message="Imported. Restart OpenIWEngine to preview.";
            }catch(Exception e){message="Import failed: "+e.getMessage();}
            finally{if(temporary!=null)temporary.delete();}
            final String feedback=message;
            runOnUiThread(()->{Toast.makeText(this,feedback,Toast.LENGTH_LONG).show();finish();});
        }).start();
    }
}
