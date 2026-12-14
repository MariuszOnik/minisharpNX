# Generowanie grafik gry przez lokalne ComfyUI (Flux schnell GGUF).
# Uzycie: python generuj_flux.py lista.json folder_wyjscia
# lista.json: [{"nazwa": "planeta_kuznia", "prompt": "...", "w": 768, "h": 768, "seed": 1}, ...]
# Gotowe pliki sa pomijane (mozna przerywac i wznawiac). Wymaga uruchomionego ComfyUI z wezlami ComfyUI-GGUF.
import json, sys, os, time, urllib.request

SERWER = "http://127.0.0.1:8188"

def graf(prompt, w, h, seed):
    return {
        "1": {"class_type": "UnetLoaderGGUF", "inputs": {"unet_name": "flux1-schnell-Q5_K_S.gguf"}},
        "2": {"class_type": "DualCLIPLoaderGGUF", "inputs": {
            "clip_name1": "t5-v1_1-xxl-encoder-Q5_K_M.gguf", "clip_name2": "clip_l.safetensors", "type": "flux"}},
        "3": {"class_type": "VAELoader", "inputs": {"vae_name": "ae.safetensors"}},
        "4": {"class_type": "CLIPTextEncode", "inputs": {"text": prompt, "clip": ["2", 0]}},
        "5": {"class_type": "CLIPTextEncode", "inputs": {"text": "", "clip": ["2", 0]}},
        "6": {"class_type": "EmptySD3LatentImage", "inputs": {"width": w, "height": h, "batch_size": 1}},
        "7": {"class_type": "KSampler", "inputs": {
            "model": ["1", 0], "positive": ["4", 0], "negative": ["5", 0], "latent_image": ["6", 0],
            "seed": seed, "steps": 4, "cfg": 1.0, "sampler_name": "euler", "scheduler": "simple", "denoise": 1.0}},
        "8": {"class_type": "VAEDecode", "inputs": {"samples": ["7", 0], "vae": ["3", 0]}},
        "9": {"class_type": "SaveImage", "inputs": {"images": ["8", 0], "filename_prefix": "kupcy"}},
    }

def wyslij(g):
    req = urllib.request.Request(SERWER + "/prompt", data=json.dumps({"prompt": g}).encode(),
                                 headers={"Content-Type": "application/json"})
    return json.loads(urllib.request.urlopen(req).read())["prompt_id"]

def czekaj(pid):
    while True:
        h = json.loads(urllib.request.urlopen(SERWER + "/history/" + pid).read())
        if pid in h:
            st = h[pid].get("status", {})
            if st.get("status_str") == "error":
                raise RuntimeError(json.dumps(st)[:2000])
            for out in h[pid]["outputs"].values():
                for im in out.get("images", []):
                    return im
        time.sleep(1)

def pobierz(im, cel):
    url = SERWER + "/view?filename=%s&subfolder=%s&type=%s" % (im["filename"], im["subfolder"], im["type"])
    with open(cel, "wb") as f:
        f.write(urllib.request.urlopen(url).read())

def main():
    lista = json.load(open(sys.argv[1], encoding="utf-8"))
    wyj = sys.argv[2]
    os.makedirs(wyj, exist_ok=True)
    for z in lista:
        cel = os.path.join(wyj, z["nazwa"] + ".png")
        if os.path.exists(cel):
            continue
        t = time.time()
        im = czekaj(wyslij(graf(z["prompt"], z.get("w", 768), z.get("h", 768), z.get("seed", 1))))
        pobierz(im, cel)
        print("%s  %.0f s" % (z["nazwa"], time.time() - t), flush=True)

main()
