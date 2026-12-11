#include "quantizer.h"
#include "java_hashmap_order.h"
#include <algorithm>
#include <bit>
#include <limits>
#include <memory>
namespace monet {
namespace {
// Integer.hashCode -> HashMap spread is bijective: distinct ARGB never need
// identityHashCode/comparable tie breaking inside a tree bin.
struct Node {
    ColorPopulation value;
    std::int32_t hash;
    Node *parent=nullptr,*left=nullptr,*right=nullptr;
    bool red=false;
};
struct Bucket {std::vector<Node*> chain; bool tree=false;};
bool red(Node* n) {return n && n->red;}
void rotate_left(Node*& root,Node* p) {
    Node* r=p->right;p->right=r->left;
    if(r->left) r->left->parent=p;
    r->parent=p->parent;
    if(!p->parent) {root=r;r->red=false;}
    else if(p==p->parent->left) p->parent->left=r;
    else p->parent->right=r;
    r->left=p;p->parent=r;
}
void rotate_right(Node*& root,Node* p) {
    Node* l=p->left;p->left=l->right;
    if(l->right) l->right->parent=p;
    l->parent=p->parent;
    if(!p->parent) {root=l;l->red=false;}
    else if(p==p->parent->right) p->parent->right=l;
    else p->parent->left=l;
    l->right=p;p->parent=l;
}
void balance(Node*& root,Node* x) {
    x->red=true;
    while(x->parent && x->parent->red) {
        Node* p=x->parent;Node* g=p->parent;
        if(!g) break;
        if(p==g->left) {
            Node* uncle=g->right;
            if(red(uncle)) {p->red=false;uncle->red=false;g->red=true;x=g;continue;}
            if(x==p->right) {x=p;rotate_left(root,x);p=x->parent;g=p->parent;}
            p->red=false;g->red=true;rotate_right(root,g);
        } else {
            Node* uncle=g->left;
            if(red(uncle)) {p->red=false;uncle->red=false;g->red=true;x=g;continue;}
            if(x==p->left) {x=p;rotate_right(root,x);p=x->parent;g=p->parent;}
            p->red=false;g->red=true;rotate_left(root,g);
        }
        break;
    }
    root->red=false;
}
Node* tree_insert(Node*& root,Node* x) {
    x->left=x->right=x->parent=nullptr;
    if(!root) {root=x;x->red=false;return nullptr;}
    Node* p=root;
    for(;;) {
        Node*& child=x->hash<p->hash?p->left:p->right;
        if(child) {p=child;continue;}
        child=x;x->parent=p;balance(root,x);return p;
    }
}
void front(Bucket& b,Node* root) {
    auto pos=std::find(b.chain.begin(),b.chain.end(),root);
    b.chain.erase(pos);b.chain.insert(b.chain.begin(),root);
}
void treeify(Bucket& b) {
    Node* root=nullptr;
    for(Node* x:b.chain) tree_insert(root,x);
    front(b,root);b.tree=true;
}
}
static std::vector<ColorPopulation> count_map(std::span<const Argb> pixels,bool merge) {
    if(pixels.size()>static_cast<std::size_t>(std::numeric_limits<std::int32_t>::max()))
        throw std::out_of_range("pixel count exceeds Java int");
    std::vector<Bucket> table(16);
    std::vector<std::unique_ptr<Node>> nodes;
    const auto spread=[](Argb c) {auto k=c.value();return k^(k>>16);};
    const auto resize=[&] {
        const auto old_size=table.size();
        std::vector<Bucket> grown(old_size*2);
        for(std::size_t i=0;i<old_size;++i) {
            const auto& old=table[i];
            auto& low=grown[i];auto& high=grown[i+old_size];
            for(Node* n:old.chain) grown[static_cast<std::uint32_t>(n->hash)&(grown.size()-1)].chain.push_back(n);
            if(old.tree) {
                for(Bucket* b:{&low,&high}) if(b->chain.size()>6) {
                    // If all nodes stay together the old tree and root survive.
                    if(b->chain.size()==old.chain.size()) b->tree=true;
                    else treeify(*b);
                }
            }
        }
        table=std::move(grown);
    };
    for(Argb pixel:pixels) {
        if(merge && nodes.size()>table.size()*3/4) resize(); // merge resizes BEFORE lookup
        auto& b=table[spread(pixel)&(table.size()-1)];
        const auto found=std::find_if(b.chain.begin(),b.chain.end(),[=](auto n){return n->value.color==pixel;});
        if(found!=b.chain.end()) {++(*found)->value.population;continue;}
        nodes.push_back(std::make_unique<Node>(Node{{pixel,1},std::bit_cast<std::int32_t>(spread(pixel))}));
        Node* n=nodes.back().get();
        if(b.tree) {
            Node* root=b.chain.front();Node* parent=tree_insert(root,n);
            b.chain.insert(std::find(b.chain.begin(),b.chain.end(),parent)+1,n);
            front(b,root);
        } else {
            const auto old_count=b.chain.size();
            if(merge) b.chain.insert(b.chain.begin(),n);else b.chain.push_back(n);
            if(old_count>=(merge?7U:8U)) {
                if(table.size()<64) resize();
                else treeify(b);
            }
        }
        if(!merge && nodes.size()>table.size()*3/4) resize();
    }
    std::vector<ColorPopulation> result;result.reserve(nodes.size());
    for(const auto& b:table) for(Node* n:b.chain) result.push_back(n->value);
    return result;
}
std::vector<ColorPopulation> QuantizerMap::quantize(std::span<const Argb> pixels) {
    return count_map(pixels,true);
}
std::vector<Argb> detail::java_hashmap_put_order(std::span<const Argb> keys) {
    std::vector<Argb> result;
    for(const auto& e:count_map(keys,false)) result.push_back(e.color);
    return result;
}
std::uint32_t JavaRandom::next(unsigned bits) {
    state_=(state_*0x5deece66dULL+11)&((1ULL<<48)-1);
    return static_cast<std::uint32_t>(state_>>(48-bits));
}
int JavaRandom::next_int(int bound) {
    if(bound<=0) throw std::invalid_argument("Random bound must be positive");
    const auto b=static_cast<std::uint32_t>(bound);
    if((b & (b-1))==0) return static_cast<int>((std::uint64_t{b}*next(31))>>31);
    for (;;) {
        const auto bits=next(31), value=bits%b;
        if (std::uint64_t{bits}-value+(b-1) < (1ULL<<31)) return static_cast<int>(value);
    }
}
PendingWallpaperColors::PendingWallpaperColors(const WSMeansResult& result) {
    // WallpaperColors.fromBitmap sorts swatches stably by decreasing population,
    // then HashMap.put REPLACES duplicate colors. Do not sum or drop zeros.
    auto sorted=result.swatches;
    std::stable_sort(sorted.begin(),sorted.end(),[](const auto& a,const auto& b){return a.population>b.population;});
    for (const auto& entry: sorted) {
        if(entry.population<0 || entry.population>std::numeric_limits<std::int32_t>::max())
            throw std::out_of_range("invalid swatch population");
        auto found=std::find_if(populations_.begin(),populations_.end(),[&](auto& e){return e.color==entry.color;});
        if(found==populations_.end()) populations_.push_back(entry);
        else found->population=entry.population;
    }
}
WallpaperColors PendingWallpaperColors::complete(std::vector<Argb> main,ColorHints hints,
                                               InputMetadata metadata,std::string source) const {
    return WallpaperColors::from_quantized_result(populations_,std::move(main),hints,std::move(metadata),std::move(source));
}
WSMeansResult CelebiQuantizer::quantize(std::span<const Argb> pixels,int maximum) {
    const auto wu=WuQuantizer::quantize(pixels,maximum);
    return WSMeansQuantizer::quantize(wu.input,wu.clusters,maximum);
}
}
