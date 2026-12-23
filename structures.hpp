#pragma once
#include <memory>
#include <stdexcept>
#include <vector>
#include <string>
#include <utility>
#include <algorithm>
#include <array>

template<class T> class Queue {
    std::unique_ptr<T[]> data;
    int cap,head=0,count=0;
public:
    explicit Queue(int n):data(new T[std::max(1,n)]),cap(std::max(1,n)){}
    bool empty() const {return !count;}
    void push(T item){
        if(count==cap) throw std::overflow_error("queue full");
        data[(head+count++)%cap]=std::move(item);
    }
    T pop(){
        if(empty()) throw std::underflow_error("queue empty");
        T item=std::move(data[head]);head=(head+1)%cap;--count;return item;
    }
};
template<class T> class Stack {
    std::unique_ptr<T[]> data;
    int cap,start=0,count=0;
public:
    explicit Stack(int n):data(new T[std::max(1,n)]),cap(std::max(1,n)){}
    bool empty() const{return !count;}
    void push(T item,bool discard=false){
        if(count==cap){
            if(!discard)throw std::overflow_error("stack full");
            start=(start+1)%cap;--count;
        }
        data[(start+count++)%cap]=std::move(item);
    }
    T pop(){
        if(empty())throw std::underflow_error("stack empty");
        return std::move(data[(start+--count)%cap]);
    }
    void clear(){while(!empty())pop();}
};
using Dim=std::array<int,3>;
using I=long long;
struct Product{
    int id=0;
    std::string name,category;
    Dim dim{};
    int grams=0;
    bool stack=true,rotate=true;
    int qty=0;
    I frequency=0,requests=0,shipped=0;
    int slot=-1;
    I score() const{return frequency+requests;}
};
class Products {
    struct Node{
        Product p;
        Node *left=nullptr,*right=nullptr,*next=nullptr;
        explicit Node(const Product& item):p(item){}
    };
    // The next chain retains registration order and supports iterative destruction.
    Node *root=nullptr,*last=nullptr;
    int count=0;
    void swap(Products& src){std::swap(root,src.root);std::swap(last,src.last);std::swap(count,src.count);}
    template<class F> static void walk(Node* n,F& fn){
        if(n){walk(n->left,fn);fn(n->p);walk(n->right,fn);}
    }
public:
    static constexpr int limit=4096;
    Products()=default;
    Products(const Products& src):Products(){for(const Product* p:src.ordered())add(*p);}
    Products(Products&& src) noexcept {swap(src);}
    Products& operator=(Products src){swap(src);return *this;}
    ~Products(){while(root){Node* next=root->next;delete root;root=next;}}
    int size() const{return count;}
    std::vector<const Product*> ordered() const{
        std::vector<const Product*> v;
        for(Node* n=root;n;n=n->next)v.push_back(&n->p);
        return v;
    }
    std::vector<const Product*> sorted() const{
        std::vector<const Product*> v;
        auto visit=[&](const Product& p){v.push_back(&p);};
        walk(root,visit);return v;
    }
    const Product* find(int id,I* comparisons=nullptr) const{
        Node* n=root;
        while(n){if(comparisons)++*comparisons;
            if(id==n->p.id)return &n->p;
            n=id<n->p.id?n->left:n->right;
        }
        return nullptr;
    }
    Product* find(int id){return const_cast<Product*>(std::as_const(*this).find(id));}
    void add(const Product& p){
        if(count>=limit)throw std::runtime_error("등록 상품 상한");
        Node** link=&root;
        while(*link){
            if((*link)->p.id==p.id)throw std::runtime_error("중복 ID");
            link=p.id<(*link)->p.id?&(*link)->left:&(*link)->right;
        }
        *link=new Node(p);
        if(last)last->next=*link;
        last=*link;++count;
    }
};
class Log{
    struct Node{std::string text;Node* next;};
    Node *head=nullptr,*tail=nullptr;
    int count=0;
    void swap(Log& src){std::swap(head,src.head);std::swap(tail,src.tail);std::swap(count,src.count);}
public:
    Log()=default;
    Log(const Log& src):Log(){src.each([&](int,const std::string& s){add(s);});}
    Log(Log&& src) noexcept{swap(src);}
    Log& operator=(Log src){swap(src);return *this;}
    ~Log(){while(head){Node* next=head->next;delete head;head=next;}}
    void add(const std::string& s){
        if(count>=100000)throw std::runtime_error("작업 기록 상한");
        Node* n=new Node{s,nullptr};
        if(tail)tail->next=n;else head=n;
        tail=n;++count;
    }
    int size() const{return count;}
    template<class F> void each(F f) const{
        int i=0;for(Node* n=head;n;n=n->next)f(++i,n->text);
    }
};
